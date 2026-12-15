/*
 * be_limits.h - Berry Limits
 *
 * Copyright (c) 2026 MrR736
 *
 * SPDX-License-Identifier: MIT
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
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 *
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
 * USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

#ifndef BNI_LIMITS_H
#define BNI_LIMITS_H

#include <stdint.h>
#include <limits.h>

#include "berry.h"

#ifdef BE_INTGER_TYPE
# if BE_INTGER_TYPE == 0
#  define BINT_MAX ((bint)INT_MAX)
#  define BINT_MIN ((bint)INT_MIN)
# elif BE_INTGER_TYPE == 1
#  define BINT_MAX ((bint)LONG_MAX)
#  define BINT_MIN ((bint)LONG_MIN)
# elif BE_INTGER_TYPE == 2
#  ifdef _WIN32
#   define BINT_MAX ((bint)INT64_MAX)
#   define BINT_MIN ((bint)INT64_MIN)
#  else
#   define BINT_MAX ((bint)LLONG_MAX)
#   define BINT_MIN ((bint)LLONG_MIN)
#  endif
# else
#  error "Unsupported integer type for bint."
# endif
#else
// #define BINT_MAX ((bint)(((~(bint)0) ^ ((bint)1 << (sizeof(bint) * 8 - 1)))))
#define BINT_MAX ((bint)((((uintmax_t)1 << (sizeof(bint) * CHAR_BIT - 1)) - 1)))
#define BINT_MIN (-BINT_MAX - 1)
#endif

#endif