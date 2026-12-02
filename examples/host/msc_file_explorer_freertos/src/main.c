/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2019 Ha Thach (tinyusb.org)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

/* Example to show how to navigate mass storage device with built-in command line.
 * Type help for list of supported commands and syntax (mostly linux commands)

 > help
 * help
        Print list of commands
 * cat
        Usage: cat [FILE]...
        Concatenate FILE(s) to standard output..
 * cd
        Usage: cd [DIR]...
        Change the current directory to DIR.
 * cp
        Usage: cp SOURCE DEST
        Copy SOURCE to DEST.
 * ls
        Usage: ls [DIR]...
        List information about the FILEs (the current directory by default).
 * pwd
        Usage: pwd
        Print the name of the current working directory.
 * mkdir
        Usage: mkdir DIR...
        Create the DIRECTORY(ies), if they do not already exist..
 * mv
        Usage: mv SOURCE DEST...
        Rename SOURCE to DEST.
 * rm
        Usage: rm [FILE]...
        Remove (unlink) the FILE(s).
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "bsp/board_api.h"
#include "tusb.h"

#include "msc_app.h"

//--------------------------------------------------------------------+
// MACRO CONSTANT TYPEDEF PROTYPES
//--------------------------------------------------------------------+

#define USBH_STACK_SIZE    (3*configMINIMAL_STACK_SIZE/2) * (CFG_TUSB_DEBUG ? 2 : 1)
#define MSC_APP_STACK_SIZE (2*configMINIMAL_STACK_SIZE)

void led_blinking_task(void);

static void usb_host_task(void *param);
static void msc_app_thread(void *param);

/*------------- MAIN -------------*/
int main(void) {
  board_init();

  printf("TinyUSB Host MassStorage Explorer Example\r\n");

  xTaskCreate(usb_host_task, "usbd", USBH_STACK_SIZE, NULL, configMAX_PRIORITIES-1, NULL);
  xTaskCreate(msc_app_thread, "msc_app", MSC_APP_STACK_SIZE, NULL, configMAX_PRIORITIES-2, NULL);

  vTaskStartScheduler();

  return 0;
}

// USB Host task
// This top level thread process all usb events and invoke callbacks
static void usb_host_task(void *param) {
  (void) param;

  // init host stack on configured roothub port
  tusb_rhport_init_t host_init = {
    .role = TUSB_ROLE_HOST,
    .speed = TUSB_SPEED_AUTO
  };

#if CFG_TUSB_MCU == OPT_MCU_SOCFPGA
  // Agilex 5: rhport 0 = USB2.0 OTG (DWC2), rhports 2 (SS) and 1 (HS) = USB3.1 (DWC3/xHCI).
  // The SS port owns the xHCI controller init, so it must be initialised before the HS port.
  #if SOCFPGA_HCD_DWC3
  // Configure the FPGA fabric from core.rbf on the SD card before any USB init,
  // as in samples/usb3 (needed in HPS first boot flow)
  extern void board_load_bitstream(void);
  board_load_bitstream();
  #endif

  #if SOCFPGA_HCD_DWC2
  if (!tusb_init(BOARD_TUH_RHPORT, &host_init)) {
    printf("Failed to init USB2 OTG port\r\n");
  }
  #endif
  #if SOCFPGA_HCD_DWC3
  // initialize host stack for usb3 SS port
  if (!tusb_init(SOCFPGA_USB3_SS_PORT, &host_init)) {
    printf("Error in initialising usb3 SS port\r\n");
  } else {
    // initialize host stack for usb3 HS port
    if (!tusb_init(SOCFPGA_USB3_HS_PORT, &host_init)) {
      printf("Error in initialising usb3 HS port\r\n");
    } else {
      printf("USB3.1 port initialized successfully\r\n");
    }
  }
  #endif
#else
  if (!tusb_init(BOARD_TUH_RHPORT, &host_init)) {
    printf("Failed to init USB Host Stack\r\n");
    vTaskSuspend(NULL);
  }
#endif

  board_init_after_tusb();

  // RTOS forever loop
  while (1) {
    // put this thread to waiting state until there is new events
    tuh_task();


  }
}

// MSC application task
// Mounts/unmounts drives and runs the CLI. All FatFs calls happen in this task;
// disk I/O waits here while usb_host_task completes the USB transfers.
static void msc_app_thread(void *param) {
  (void) param;

  msc_app_init();

  while (1) {
    msc_app_task(); // blocks in board_getchar() until a key is received
  }
}

//--------------------------------------------------------------------+
// TinyUSB Callbacks
//--------------------------------------------------------------------+

void tuh_mount_cb(uint8_t dev_addr) {
  (void) dev_addr;
}

void tuh_umount_cb(uint8_t dev_addr) {
  (void) dev_addr;
}

//--------------------------------------------------------------------+
// Blinking Task
//--------------------------------------------------------------------+
void led_blinking_task(void) {
  const uint32_t interval_ms = 1000;
  static uint32_t start_ms = 0;

  static bool led_state = false;

  // Blink every interval ms
  if (board_millis() - start_ms < interval_ms) return; // not enough time
  start_ms += interval_ms;

  board_led_write(led_state);
  led_state = 1 - led_state; // toggle
}
