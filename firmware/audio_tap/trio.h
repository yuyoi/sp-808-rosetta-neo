// Reads EBCK, ELRCK, EDA0, EDA1 and EDA2 through the camera input of the ESP32-S3: one byte per bit clock, straight into memory (DMA, a ring of 24 pieces, ~35 ms).
// All three pairs come from the same clock edge, so they can not sit apart from each other.
#pragma once
#include <driver/gpio.h>
#include <esp_private/gdma.h>
#include <esp_private/periph_ctrl.h>
#include <esp_rom_gpio.h>
#include <hal/cam_ll.h>
#include <hal/dma_types.h>
#include <soc/gpio_pins.h>
#include <soc/gpio_sig_map.h>
#include <soc/lcd_cam_struct.h>
#include "bits3.h"
struct Trio {
  static constexpr int NODES = 24, SIZE = 45 * 64;                             // 45 frames a piece
  dma_descriptor_t* d = nullptr; uint8_t* mem = nullptr; gdma_channel_handle_t ch = nullptr; int pos = 0; uint32_t lost = 0; const char* why = nullptr;
  void give(int i) { d[i].dw0.suc_eof = 0; d[i].dw0.err_eof = 0; d[i].dw0.length = 0; d[i].dw0.size = SIZE; __sync_synchronize(); d[i].dw0.owner = 1; }
  bool full(int i) const { return !((volatile dma_descriptor_t*)d)[i].dw0.owner; }
  bool begin(gpio_num_t bck, gpio_num_t lrck, gpio_num_t a, gpio_num_t b, gpio_num_t c) {
    d = (dma_descriptor_t*)heap_caps_calloc(NODES, sizeof *d, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL); mem = (uint8_t*)heap_caps_aligned_alloc(4, NODES * SIZE, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL); if (!d || !mem) return why = "no memory", false;
    for (int i = 0; i < NODES; i++) { d[i].buffer = mem + i * SIZE; d[i].next = &d[(i + 1) % NODES]; give(i); }
    PERIPH_RCC_ACQUIRE_ATOMIC(PERIPH_LCD_CAM_MODULE, users) { if (!users) { cam_ll_enable_bus_clock(0, true); cam_ll_reset_register(0); } }
    PERIPH_RCC_ATOMIC() { cam_ll_select_clk_src(0, CAM_CLK_SRC_PLL160M); cam_ll_set_group_clock_coeff(0, 2, 0, 0); cam_ll_enable_clk(0, true); }
    lcd_cam_dev_t* v = &LCD_CAM; cam_ll_stop(v); cam_ll_reset(v); cam_ll_fifo_reset(v);
    cam_ll_enable_stop_signal(v, false); cam_ll_enable_vsync_generate_eof(v, false); cam_ll_set_recv_data_bytelen(v, SIZE - 1); cam_ll_enable_rgb_yuv_convert(v, false); cam_ll_set_input_data_width(v, 8);
    cam_ll_enable_invert_pclk(v, false); cam_ll_enable_invert_de(v, false); cam_ll_enable_invert_hsync(v, false); cam_ll_enable_invert_vsync(v, false); cam_ll_enable_vsync_filter(v, false); cam_ll_set_vh_de_mode(v, false);
    const struct { gpio_num_t pin; int sig; } in[] = {{a, CAM_DATA_IN0_IDX}, {b, CAM_DATA_IN1_IDX}, {c, CAM_DATA_IN2_IDX}, {lrck, CAM_DATA_IN3_IDX}, {bck, CAM_PCLK_IDX}};
    for (auto& i : in) { gpio_reset_pin(i.pin); gpio_set_pull_mode(i.pin, GPIO_FLOATING); gpio_set_direction(i.pin, GPIO_MODE_INPUT); esp_rom_gpio_connect_in_signal(i.pin, i.sig, false); }
    for (int s : {CAM_DATA_IN4_IDX, CAM_DATA_IN5_IDX, CAM_DATA_IN6_IDX, CAM_DATA_IN7_IDX, CAM_V_SYNC_IDX}) esp_rom_gpio_connect_in_signal(GPIO_MATRIX_CONST_ZERO_INPUT, s, false);
    for (int s : {CAM_H_ENABLE_IDX, CAM_H_SYNC_IDX}) esp_rom_gpio_connect_in_signal(GPIO_MATRIX_CONST_ONE_INPUT, s, false);
    gdma_channel_alloc_config_t cfg = {}; cfg.direction = GDMA_CHANNEL_DIRECTION_RX; if (gdma_new_ahb_channel(&cfg, &ch) != ESP_OK) return why = "no DMA channel", false;
    if (gdma_connect(ch, GDMA_MAKE_TRIGGER(GDMA_TRIG_PERIPH_CAM, 0)) != ESP_OK) return why = "DMA not connected", false;
    gdma_strategy_config_t s = {}; gdma_apply_strategy(ch, &s); if (gdma_start(ch, (intptr_t)d) != ESP_OK) return why = "DMA not started", false;
    cam_ll_start(v); return true;
  }
  // it waits for the start of a picture: one pulse on VSYNC, then it runs on for ever
  void kick() { esp_rom_gpio_connect_in_signal(GPIO_MATRIX_CONST_ONE_INPUT, CAM_V_SYNC_IDX, false); vTaskDelay(1); esp_rom_gpio_connect_in_signal(GPIO_MATRIX_CONST_ZERO_INPUT, CAM_V_SYNC_IDX, false); }
  // the next piece, or null = not there yet. next() when it is used up
  const uint8_t* piece() {
    if (!full(pos)) return nullptr;
    int n = 0; for (int i = 0; i < NODES; i++) n += full(i);
    if (n >= NODES - 1) { lost++; for (int i = 0; i < NODES; i++) give(i); while (!full(pos)) { static int tries; if (++tries > 200) { tries = 0; return nullptr; } for (int i = 0; i < NODES; i++) if (full(i)) { pos = i; break; } vTaskDelay(1); } }      // came too late
    return mem + pos * SIZE;
  }
  void next() { give(pos); pos = (pos + 1) % NODES; }
};
