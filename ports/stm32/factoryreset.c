/*
 * This file is part of the MicroPython project, http://micropython.org/
 *
 * The MIT License (MIT)
 *
 * Copyright (c) 2013-2019 Damien P. George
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
 */

#include "py/runtime.h"
#include "py/mperrno.h"
#include "extmod/vfs_fat.h"
#include "systick.h"
#include "led.h"
#include "storage.h"
#include "factoryreset.h"

#if MICROPY_HW_F469_SPECTER_FACTORY_RESET
#include "flash.h"
#include "py/mphal.h"
#endif

#if MICROPY_HW_ENABLE_STORAGE

#if MICROPY_HW_F469_SPECTER_FACTORY_RESET
static const char fresh_boot_py[] =
"# boot.py -- run on boot-up\r\n"
"print('boot.py: starting')\r\n"
"print('boot.py: done')\r\n"
;

static const char fresh_main_py[] =
"# main.py -- run Specter DIY firmware\r\n"
"import pyb\r\n"
"pyb.LED(1).on()\r\n"
"try:\r\n"
"    from main import main\r\n"
"    main()\r\n"
"except Exception as e:\r\n"
"    pyb.LED(3).on()\r\n"
"    import udisplay\r\n"
"    udisplay.init()\r\n"
"    import lvgl as lv\r\n"
"    th = lv.theme_material_init(210, lv.font_roboto_22)\r\n"
"    lv.theme_set_current(th)\r\n"
"    scr = lv.scr_act()\r\n"
"    lbl = lv.label(scr)\r\n"
"    lbl.set_text('ERR: ' + str(e)[:200])\r\n"
"    for i in range(1000):\r\n"
"        udisplay.update(30)\r\n"
;
#else
static const char fresh_boot_py[] =
"# boot.py -- run on boot-up\r\n"
"# can run arbitrary Python, but best to keep it minimal\r\n"
"\r\n"
"import machine\r\n"
"import pyb\r\n"
"pyb.country('US') # ISO 3166-1 Alpha-2 code, eg US, GB, DE, AU\r\n"
"#pyb.main('main.py') # main script to run after this one\r\n"
#if MICROPY_HW_ENABLE_USB
"#pyb.usb_mode('VCP+MSC') # act as a serial and a storage device\r\n"
"#pyb.usb_mode('VCP+HID') # act as a serial device and a mouse\r\n"
#endif
;

static const char fresh_main_py[] =
"# main.py -- put your code here!\r\n"
;
#endif

#if MICROPY_HW_ENABLE_USB
static const char fresh_pybcdc_inf[] =
#include "genhdr/pybcdc_inf.h"
;

static const char fresh_readme_txt[] =
"This is a MicroPython board\r\n"
"\r\n"
"You can get started right away by writing your Python code in 'main.py'.\r\n"
"\r\n"
"For a serial prompt:\r\n"
" - Windows: you need to go to 'Device manager', right click on the unknown device,\r\n"
"   then update the driver software, using the 'pybcdc.inf' file found on this drive.\r\n"
"   Then use a terminal program like Hyperterminal or putty.\r\n"
" - Mac OS X: use the command: screen /dev/tty.usbmodem*\r\n"
" - Linux: use the command: screen /dev/ttyACM0\r\n"
"\r\n"
"Please visit http://micropython.org/help/ for further help.\r\n"
;
#endif

typedef struct _factory_file_t {
    const char *name;
    size_t len;
    const char *data;
} factory_file_t;

static const factory_file_t factory_files[] = {
    {"boot.py", sizeof(fresh_boot_py) - 1, fresh_boot_py},
    {"main.py", sizeof(fresh_main_py) - 1, fresh_main_py},
    #if MICROPY_HW_ENABLE_USB
    {"pybcdc.inf", sizeof(fresh_pybcdc_inf) - 1, fresh_pybcdc_inf},
    {"README.txt", sizeof(fresh_readme_txt) - 1, fresh_readme_txt},
    #endif
};

#if MICROPY_HW_F469_SPECTER_FACTORY_RESET

MP_WEAK int factory_reset_make_files(FATFS *fatfs) {
    for (size_t i = 0; i < MP_ARRAY_SIZE(factory_files); ++i) {
        const factory_file_t *f = &factory_files[i];
        FIL fp;
        if (f_open(fatfs, &fp, f->name, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) {
            return -MP_EIO;
        }
        UINT n = 0;
        FRESULT write_result = f_write(&fp, f->data, f->len, &n);
        FRESULT close_result = f_close(&fp);
        if (write_result != FR_OK || n != f->len || close_result != FR_OK) {
            return -MP_EIO;
        }
    }
    return 0;
}

MP_WEAK int factory_reset_create_filesystem(uint part_num, const TCHAR *label) {
    led_state(PYB_LED_GREEN, 1);
    uint32_t start_tick = HAL_GetTick();

    fs_user_mount_t vfs = {0};
    pyb_flash_init_vfs(&vfs, part_num);
    uint8_t working_buf[FF_MAX_SS];
    int ret = 0;
    if (f_mkfs(&vfs.fatfs, FM_FAT, 0, working_buf, sizeof(working_buf)) != FR_OK) {
        ret = -MP_ENODEV;
    } else if (f_setlabel(&vfs.fatfs, label) != FR_OK ||
        factory_reset_make_files(&vfs.fatfs) != 0 || storage_flush() != 0) {
        ret = -MP_EIO;
    }
    if (ret != 0) {
        mp_printf(&mp_plat_print, "MPY: can't create flash filesystem\n");
    }

    systick_wait_at_least(start_tick, 200);
    led_state(PYB_LED_GREEN, 0);
    return ret;
}

extern const uint32_t _specter_wipe_start;
#define WIPE_SECTOR_SIZE (128 * 1024)
#define WIPE_CHUNK_BLOCKS (8)
#define WIPE_RECORD ((volatile const uint32_t *)&_specter_wipe_start)

static bool wipe_completed;

bool specter_take_completed_wipe(void) {
    bool completed = wipe_completed;
    wipe_completed = false;
    return completed;
}

bool specter_wipe_pending(void) {
    // Any partially programmed word is treated as pending after a power cut.
    return WIPE_RECORD[0] != UINT32_MAX || WIPE_RECORD[1] != UINT32_MAX;
}

static void specter_hold_power(void) {
    mp_hal_pin_output(pin_B15);
    mp_hal_pin_write(pin_B15, 1);
}

NORETURN void specter_storage_halt(void) {
    specter_hold_power();
    led_state(PYB_LED_GREEN, 0);
    led_state(4, 0);
    led_state(3, 1); // red: storage failure, power-cycle to retry
    __disable_irq();
    for (;;) {
        __WFI();
    }
}

NORETURN void specter_wipe_request(void) {
    specter_hold_power();
    const uint32_t pending = 0;
    uintptr_t address = (uintptr_t)&WIPE_RECORD[MICROPY_HW_F469DISC_DISABLE_QSPI];
    if (WIPE_RECORD[!MICROPY_HW_F469DISC_DISABLE_QSPI] != UINT32_MAX ||
        flash_write(address, &pending, 1) != 0) {
        specter_storage_halt();
    }
    // Read the programmed word after invalidating the flash data cache.
    if (FLASH->ACR & FLASH_ACR_DCEN) {
        __HAL_FLASH_DATA_CACHE_DISABLE();
        __HAL_FLASH_DATA_CACHE_RESET();
        __HAL_FLASH_DATA_CACHE_ENABLE();
    }
    if (WIPE_RECORD[MICROPY_HW_F469DISC_DISABLE_QSPI] != pending) {
        specter_storage_halt();
    }
    NVIC_SystemReset();
    for (;;) {
    }
}

int specter_wipe_recover(void) {
    specter_hold_power();
    led_state(4, 1); // blue: wipe in progress

    // A non-erased word in exactly the current policy slot is a durable
    // wipe request, including a torn program or a torn final sector erase.
    // Reject the opposite or ambiguous policy, but repeat the idempotent
    // wipe for any partially programmed word in our own slot.
    if (WIPE_RECORD[!MICROPY_HW_F469DISC_DISABLE_QSPI] != UINT32_MAX ||
        WIPE_RECORD[MICROPY_HW_F469DISC_DISABLE_QSPI] == UINT32_MAX ||
        storage_init() != 0) {
        return -MP_EIO;
    }

    uint32_t end = storage_get_block_count();
    uint32_t expected_end = FLASH_PART1_START_BLOCK + 192; // F469 internal FS
    #if defined(MICROPY_HW_BDEV2_IOCTL)
    if (FLASH_PART2_START_BLOCK != expected_end) {
        return -MP_EIO;
    }
    expected_end += MICROPY_HW_SPIFLASH_SIZE_BITS / 8 / FLASH_BLOCK_SIZE;
    #endif
    if (end != expected_end) {
        return -MP_EIO;
    }

    // Overwrite from the block driver before mounting either filesystem.
    // Read back the entire range after all writes; subsequent writes to a
    // different block in the same sector can rewrite previously checked data.
    static const uint8_t zeros[WIPE_CHUNK_BLOCKS * FLASH_BLOCK_SIZE];
    for (uint32_t block = FLASH_PART1_START_BLOCK; block < end; block += WIPE_CHUNK_BLOCKS) {
        uint32_t count = MIN(end - block, WIPE_CHUNK_BLOCKS);
        if (storage_write_blocks(zeros, block, count) != 0) {
            return -MP_EIO;
        }
    }
    if (storage_flush() != 0) {
        return -MP_EIO;
    }
    uint8_t actual[sizeof(zeros)];
    for (uint32_t block = FLASH_PART1_START_BLOCK; block < end; block += WIPE_CHUNK_BLOCKS) {
        uint32_t count = MIN(end - block, WIPE_CHUNK_BLOCKS);
        if (storage_read_blocks_persistent(actual, block, count) != 0 ||
            memcmp(actual, zeros, count * FLASH_BLOCK_SIZE) != 0) {
            return -MP_EIO;
        }
    }
    if (factory_reset_create_filesystem(1, MICROPY_HW_FLASH_FS_LABEL) != 0) {
        return -MP_EIO;
    }
    #if defined(MICROPY_HW_BDEV2_IOCTL)
    if (factory_reset_create_filesystem(2, MICROPY_HW_FLASH_FS2_LABEL) != 0) {
        return -MP_EIO;
    }
    #endif
    return 0;
}

int specter_wipe_finish(void) {
    // Clear the record only after overwrite, readback, format and mount
    // succeeded. A torn erase leaves the device in recovery.
    if (flash_erase((uintptr_t)WIPE_RECORD, WIPE_SECTOR_SIZE / sizeof(uint32_t)) != 0 ||
        specter_wipe_pending()) {
        return -MP_EIO;
    }
    led_state(4, 0);
    wipe_completed = true;
    return 0;
}
#else // Generic STM32 factory reset

MP_WEAK void factory_reset_make_files(FATFS *fatfs) {
    for (int i = 0; i < MP_ARRAY_SIZE(factory_files); ++i) {
        const factory_file_t *f = &factory_files[i];
        FIL fp;
        FRESULT res = f_open(fatfs, &fp, f->name, FA_WRITE | FA_CREATE_ALWAYS);
        if (res == FR_OK) {
            UINT n;
            f_write(&fp, f->data, f->len, &n);
            f_close(&fp);
        }
    }
}

MP_WEAK int factory_reset_create_filesystem(uint part_num, const TCHAR* label) {
    // LED on to indicate creation of local filesystem
    led_state(PYB_LED_GREEN, 1);
    uint32_t start_tick = HAL_GetTick();

    fs_user_mount_t vfs;
    pyb_flash_init_vfs(&vfs, part_num);
    uint8_t working_buf[FF_MAX_SS];
    FRESULT res = f_mkfs(&vfs.fatfs, FM_FAT, 0, working_buf, sizeof(working_buf));
    if (res != FR_OK) {
        mp_printf(&mp_plat_print, "MPY: can't create flash filesystem\n");
        return -MP_ENODEV;
    }

    // Set label
    f_setlabel(&vfs.fatfs, label);

    // Populate the filesystem with factory files
    factory_reset_make_files(&vfs.fatfs);

    // Keep LED on for at least 200ms
    systick_wait_at_least(start_tick, 200);
    led_state(PYB_LED_GREEN, 0);

    return 0; // success
}

#endif // MICROPY_HW_F469_SPECTER_FACTORY_RESET

#endif // MICROPY_HW_ENABLE_STORAGE
