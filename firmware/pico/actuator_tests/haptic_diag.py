# Haptic driver diagnostic: toggles GPIO15 and reads the transistor base
# voltage on GPIO26 (ADC0). Jumper GPIO26 (pin 31) to the BASE row only;
# the collector/VSYS rows can exceed 3.3V and would damage the ADC pin.
from machine import Pin, ADC
import time

drive = Pin(15, Pin.OUT, value=0)
probe = ADC(26)


def volts():
    return sum(probe.read_u16() for _ in range(16)) / 16 * 3.3 / 65535


for state in (0, 1, 0, 1):
    drive.value(state)
    time.sleep_ms(1500)
    print("GPIO15 {} -> base {:.2f} V".format("ON " if state else "OFF", volts()))
drive.value(0)
