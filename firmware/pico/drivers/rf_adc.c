#include "rf_adc.h"

#include "../core/blocks.h"
#include "../core/config.h"

#include "hardware/adc.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "pico/stdlib.h"

#define PAIRS_PER_BLOCK (2 * BLOCK_SAMPLES)

static uint16_t buffers[2][PAIRS_PER_BLOCK];
static int channel[2];
static volatile uint32_t completed;
static uint32_t next_block;

static void on_block_done(void){
    for(int i = 0; i < 2; i++){
        uint c = (uint)channel[i];
        if(dma_channel_get_irq0_status(c)){
            dma_channel_acknowledge_irq0(c);
            dma_channel_set_write_addr(c, buffers[i], false);
            completed++;
        }
    }
}

static void configure_channel(int i, int chain_to){
    dma_channel_config config = dma_channel_get_default_config((uint)channel[i]);
    channel_config_set_transfer_data_size(&config, DMA_SIZE_16);
    channel_config_set_read_increment(&config, false);
    channel_config_set_write_increment(&config, true);
    channel_config_set_dreq(&config, DREQ_ADC);
    channel_config_set_chain_to(&config, (uint)chain_to);
    dma_channel_configure((uint)channel[i], &config, buffers[i], &adc_hw->fifo, PAIRS_PER_BLOCK, false);
}

static void begin(void){
    completed = 0;
    next_block = 0;
    adc_select_input(0);
    adc_set_round_robin(0x3);
    adc_fifo_setup(true, true, 1, false, false);
    adc_set_clkdiv(0); // back to back: 500 ksps. A divider of 95 loses every other sample.
    adc_fifo_drain();
    hw_set_bits(&adc_hw->fcs, ADC_FCS_OVER_BITS | ADC_FCS_UNDER_BITS); // clear old flags

    configure_channel(0, channel[1]);
    configure_channel(1, channel[0]);
    for(int i = 0; i < 2; i++){
        dma_channel_acknowledge_irq0((uint)channel[i]);
        dma_channel_set_irq0_enabled((uint)channel[i], true);
    }
    irq_set_enabled(DMA_IRQ_0, true);
    dma_channel_start((uint)channel[0]);
    adc_run(true);
}

void rf_adc_start(void){
    adc_init();
    adc_gpio_init(26);
    adc_gpio_init(27);
    gpio_pull_down(26); // so an unplugged board reads near 0 instead of floating
    gpio_pull_down(27);
    channel[0] = dma_claim_unused_channel(true);
    channel[1] = dma_claim_unused_channel(true);
    irq_set_exclusive_handler(DMA_IRQ_0, on_block_done);
    begin();
}

void rf_adc_restart(void){
    irq_set_enabled(DMA_IRQ_0, false);
    adc_run(false);
    for(int i = 0; i < 2; i++){
        dma_channel_set_irq0_enabled((uint)channel[i], false);
        configure_channel(i, channel[i]);
    }
    for(int i = 0; i < 2; i++){
        dma_channel_abort((uint)channel[i]);
    }
    busy_wait_us(10); // let the last conversion finish
    adc_fifo_drain();
    begin();
}

const uint16_t *rf_adc_wait(uint32_t *lost){
    int buffer = blocks_take(completed, &next_block, lost);
    while(buffer < 0){
        tight_loop_contents();
        buffer = blocks_take(completed, &next_block, lost);
    }
    return buffers[buffer];
}

int rf_adc_overflowed(void){
    return (adc_hw->fcs & ADC_FCS_OVER_BITS) != 0;
}