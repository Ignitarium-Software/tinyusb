#include "bsp/board_api.h"
#include "socfpga_smmu.h"
#include "socfpga_console.h"
#include "socfpga_interrupt.h"

#include "FreeRTOSConfig.h"

#include <stdio.h>

//--------------------------------------------------------------------+
// setbuf() wrapper (linked with -Wl,--wrap=setbuf, see family.cmake)
//
// newlib's printf on an unbuffered (__SNBF) stream uses __sbprintf(), which
// passes an uninitialised on-stack FILE lock to __retarget_lock_init_recursive.
// The FreeRTOS wrapper keeps any non-NULL value, so the later lock acquire
// dereferences stack garbage and crashes. Instead of making stdout
// unbuffered, give it a 1-byte fully-buffered buffer: every byte is still
// flushed immediately, but printf takes the normal locked path.
//--------------------------------------------------------------------+
void __real_setbuf(FILE *fp, char *buf);
void __wrap_setbuf(FILE *fp, char *buf);

void __wrap_setbuf(FILE *fp, char *buf) {
  static char stdout_buf[1];

  if (fp == stdout && buf == NULL) {
    (void) setvbuf(fp, stdout_buf, _IOFBF, sizeof(stdout_buf));
    return;
  }

  __real_setbuf(fp, buf);
}

void board_init(void) {
  interrupt_init_gic();

  (void) smmu_enable();

  (void) console_init(configCONSOLE_UART_ID, "115200-8N1");
}

void board_init_after_tusb(void) {}

void board_led_write(bool state) {
  (void) state;
}

uint32_t board_button_read(void) {
  return 0;
}

// Blocks until a byte is received. console_read() returns 0 on success, not a byte count.
int board_uart_read(uint8_t *buf, int len) {
  (void) len;
  return (console_read(buf, 1) == 0) ? 1 : 0;
}

int board_uart_write(void const *buf, int len) {
  return console_write((unsigned char *)(uintptr_t) buf, len);
}

int board_getchar(void) {
  uint8_t ch;
  return board_uart_read(&ch, 1) == 1 ? ch : -1;
}

void board_putchar(int c) {
  uint8_t ch = (uint8_t) c;
  (void) board_uart_write(&ch, 1);
}

uint32_t tusb_time_millis_api(void) {
  return board_millis();
}

void vApplicationMallocFailedHook(void) {
  taskDISABLE_INTERRUPTS();
  for (;;) {}
}

void vApplicationIdleHook(void) {}

void vApplicationTickHook(void) {}

#if CFG_TUSB_OS == OPT_OS_NONE
uint32_t board_millis(void) {
  uint64_t counter;
  uint64_t frequency;
  __asm volatile("mrs %0, cntpct_el0" : "=r"(counter));
  __asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
  return frequency ? (uint32_t) ((counter * 1000U) / frequency) : 0;
}
#endif
