# ADC throughput check for the RF sample rate (docs/architecture/README.md).
# Can the Pico sample both sector inputs (GPIO26 = ADC0 front, GPIO27 = ADC1
# back) fast enough to see Wi-Fi inter-frame gaps? Target: 500 ksps total,
# round-robin = 250 ksps per sector, sustained, with feature extraction
# keeping up (each 10 ms block processed in under 10 ms).
#
#   1. plain read_u16() loop  : what MicroPython alone can do
#   2. one DMA capture, 80 ms : the hardware rate and the channel order
#   3. ping-pong DMA, RUN_S   : sustained capture + viper feature extraction
#
# Results: TESTING.md Phase 0 step 8.
#
# Needs MicroPython 1.22+ (rp2.DMA). The RF boards aren't needed: floating
# inputs are fine for the rate numbers. To also check the channel order, put
# a 10k pot between 3V3 and GND with the wiper on GPIO26, and GPIO27 to GND
# through 1k; step 2 should then show ch0 following the pot and ch1 near 0.
from machine import ADC, mem32
import array
import time
import micropython
import rp2

RUN_S = 5
BLOCK_SAMPLES = 2500  # per channel per block: 10 ms at 250 ksps
TOTAL_SPS = 500_000
GAP_THRESH = 1000  # raw 12-bit; placeholder until the detector idle level is measured

ADC_BASE = 0x4004C000
CS = ADC_BASE + 0x00
FCS = ADC_BASE + 0x08
FIFO = ADC_BASE + 0x0C
DIV = ADC_BASE + 0x10
CS_EN = 1 << 0
CS_START_MANY = 1 << 3
RROBIN_CH0_CH1 = 0b11 << 16
FCS_EN = 1 << 0
FCS_DREQ_EN = 1 << 3
FCS_UNDER = 1 << 8
FCS_OVER = 1 << 9
FCS_THRESH_1 = 1 << 24
DREQ_ADC = 36
# DIV = 0 runs conversions back-to-back (96 clocks of the 48 MHz clk_adc =
# 500 ksps). Measured on 2026-10-28: DIV.INT = 95, nominally also 96 clocks,
# gave only 249.5 ksps; the timer fires while the previous conversion is
# still finishing, so every other trigger is lost.
TARGET_DIV = 0

# Creating the ADC objects sets up the GPIO26/27 pads and powers the ADC.
adc0 = ADC(26)
adc1 = ADC(27)


def adc_start(div=TARGET_DIV):
    # Call only after the DMA channel is armed: at 500 ksps the 4-entry FIFO
    # overflows in 8 us.
    mem32[CS] = CS_EN  # stop free-running, AINSEL = 0 so ch0 comes first
    mem32[DIV] = div
    mem32[FCS] = FCS_EN | FCS_DREQ_EN | FCS_THRESH_1
    while (mem32[FCS] >> 16) & 0xF:  # drain stale samples
        mem32[FIFO]
    mem32[FCS] = FCS_EN | FCS_DREQ_EN | FCS_THRESH_1 | FCS_UNDER | FCS_OVER  # W1C flags
    mem32[CS] = CS_EN | RROBIN_CH0_CH1 | CS_START_MANY


def adc_stop():
    over = mem32[FCS] & FCS_OVER
    mem32[CS] = CS_EN
    time.sleep_us(10)
    while (mem32[FCS] >> 16) & 0xF:
        mem32[FIFO]
    mem32[FCS] = FCS_UNDER | FCS_OVER  # FIFO and DREQ off, flags cleared
    mem32[DIV] = 0
    return bool(over)


def new_buf(n):
    return array.array("H", bytearray(2 * n))


@micropython.viper
def block_stats(buf, n: int, thresh: int, out):
    # Samples alternate ch0, ch1. out = sum0, max0, gaps0, sum1, max1, gaps1
    p = ptr16(buf)
    o = ptr32(out)
    s0 = 0
    m0 = 0
    g0 = 0
    s1 = 0
    m1 = 0
    g1 = 0
    i = 0
    while i < n:
        v = p[i] & 0xFFF
        s0 += v
        if v > m0:
            m0 = v
        if v < thresh:
            g0 += 1
        v = p[i + 1] & 0xFFF
        s1 += v
        if v > m1:
            m1 = v
        if v < thresh:
            g1 += 1
        i += 2
    o[0] = s0
    o[1] = m0
    o[2] = g0
    o[3] = s1
    o[4] = m1
    o[5] = g1


def python_loop_rate(pairs=5000):
    t0 = time.ticks_us()
    for _ in range(pairs):
        adc0.read_u16()
        adc1.read_u16()
    dt = time.ticks_diff(time.ticks_us(), t0)
    return 2 * pairs * 1_000_000 // dt


def one_shot(div=TARGET_DIV):
    n = 2 * BLOCK_SAMPLES * 8  # 80 ms of both channels at the target rate
    buf = new_buf(n)
    dma = rp2.DMA()
    ctrl = dma.pack_ctrl(size=1, inc_read=False, inc_write=True, treq_sel=DREQ_ADC)
    dma.config(read=FIFO, write=buf, count=n, ctrl=ctrl, trigger=True)
    t0 = time.ticks_us()
    adc_start(div)
    # Check for overflow while the DMA is still draining the FIFO; once it
    # stops, the free-running ADC overflows the FIFO within microseconds.
    while dma.count > 64:
        pass
    over = bool(mem32[FCS] & FCS_OVER)
    while dma.active():
        pass
    dt = time.ticks_diff(time.ticks_us(), t0)
    adc_stop()
    dma.close()
    out = array.array("i", [0] * 6)
    block_stats(buf, n, GAP_THRESH, out)
    half = n // 2
    return n * 1_000_000 // dt, over, out[0] // half, out[3] // half


def sustained():
    n = 2 * BLOCK_SAMPLES
    block_us = BLOCK_SAMPLES * 1_000_000 // (TOTAL_SPS // 2)
    bufs = (new_buf(n), new_buf(n))
    chans = (rp2.DMA(), rp2.DMA())
    for i in (0, 1):
        ctrl = chans[i].pack_ctrl(size=1, inc_read=False, inc_write=True,
                                  treq_sel=DREQ_ADC, chain_to=chans[1 - i].channel)
        chans[i].config(read=FIFO, write=bufs[i], count=n, ctrl=ctrl, trigger=(i == 0))
    out = array.array("i", [0] * 6)
    blocks = late = 0
    worst_us = total_us = 0
    i = 0
    adc_start()
    t_start = time.ticks_us()
    end = time.ticks_add(time.ticks_ms(), RUN_S * 1000)
    while time.ticks_diff(end, time.ticks_ms()) > 0:
        while chans[i].active():
            pass
        # Re-arm before the other channel finishes and chains back to this one,
        # otherwise it restarts at the end of its buffer and writes past it.
        chans[i].config(write=bufs[i], count=n, trigger=False)
        t0 = time.ticks_us()
        block_stats(bufs[i], n, GAP_THRESH, out)
        dt = time.ticks_diff(time.ticks_us(), t0)
        total_us += dt
        worst_us = max(worst_us, dt)
        blocks += 1
        if not chans[1 - i].active():
            late += 1  # the next block was already full before we got to it
            if late > 3:
                break  # two blocks behind would overwrite unread data
        i = 1 - i
    sps = blocks * n * 1_000_000 // time.ticks_diff(time.ticks_us(), t_start)
    over = adc_stop()
    for ch in chans:
        ch.close()
    return blocks, late, worst_us, total_us // max(blocks, 1), block_us, over, out, sps


print("1. read_u16() loop")
py_sps = python_loop_rate()
print("   {} samples/s total ({} per channel)".format(py_sps, py_sps // 2))

print("2. single DMA capture, 80 ms")
sps, over1, mean0, mean1 = one_shot()
print("   {} samples/s total, FIFO overflow: {}".format(sps, over1))
print("   mean raw ch0 (GPIO26) = {}, ch1 (GPIO27) = {}".format(mean0, mean1))

print("3. sustained ping-pong DMA + viper features, {} s".format(RUN_S))
blocks, late, worst, avg, block_us, over3, out, sps3 = sustained()
print("   {} samples/s total; blocks {} (expected ~{}), late {}, FIFO overflow: {}".format(
    sps3, blocks, RUN_S * 1_000_000 // block_us, late, over3))
print("   feature time per block: avg {} us, worst {} us, budget {} us ({}% of one core)".format(
    avg, worst, block_us, 100 * avg // block_us))
print("   last block: ch0 mean {} max {} gaps {} | ch1 mean {} max {} gaps {}".format(
    out[0] // BLOCK_SAMPLES, out[1], out[2], out[3] // BLOCK_SAMPLES, out[4], out[5]))

ok = abs(sps - TOTAL_SPS) < TOTAL_SPS // 100 and not over1 and not over3 \
    and late == 0 and worst < block_us
print("RESULT: {}".format("PASS" if ok else "FAIL"))
