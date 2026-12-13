/*
 * This file is part of the MicroPython project, http://micropython.org/
 *
 * The MIT License (MIT)
 *
 * Copyright (c) 2019 Damien P. George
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
#ifndef MICROPY_INCLUDED_STM32_FACTORYRESET_H
#define MICROPY_INCLUDED_STM32_FACTORYRESET_H

#include "lib/oofatfs/ff.h"

int factory_reset_create_filesystem(uint part_num, const TCHAR* label);

#if MICROPY_HW_F469_SPECTER_FACTORY_RESET
int factory_reset_make_files(FATFS *fatfs);
bool specter_take_completed_wipe(void);
bool specter_wipe_pending(void);
int specter_wipe_recover(void);
int specter_wipe_finish(void);
NORETURN void specter_wipe_request(void);
NORETURN void specter_storage_halt(void);
#else
void factory_reset_make_files(FATFS *fatfs);
#endif

#endif // MICROPY_INCLUDED_STM32_FACTORYRESET_H
