/*
 * BNI - Berry Native Interface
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

#ifndef BNI_H
#define BNI_H

#include <stdint.h>
#include <stddef.h>
#include "berry.h"

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(BNI_BUILD)
# define BNIEXPORT __declspec(dllexport)
#else
# define BNIEXPORT __declspec(dllimport)
#endif
# define BNICALL   __stdcall
#elif defined(__GNUC__) || defined(__clang__)
# define BNIEXPORT __attribute__((visibility("default")))
# define BNICALL
#else
# define BNIEXPORT
# define BNICALL
#endif

#define BNI_VERSION_MAJOR 1
#define BNI_VERSION_MINOR 0
#define BNI_VERSION_PATCH 1

#define BNI_MAKE_VERSION(maj, min, pat) \
	((((uint32_t)(maj) & 0x3FF) << 20) | (((uint32_t)(min) & 0x3FF) << 10) | ((uint32_t)(pat) & 0x3FF))

#define BNI_GET_VERSION_MAJOR(v) (((v) >> 20) & 0x3FF)
#define BNI_GET_VERSION_MINOR(v) (((v) >> 10) & 0x3FF)
#define BNI_GET_VERSION_PATCH(v) ((v) & 0x3FF)

#define BNI_VERSION BNI_MAKE_VERSION(BNI_VERSION_MAJOR,BNI_VERSION_MINOR,BNI_VERSION_PATCH)

#define BNI_ABI_VERSION BNI_MAKE_VERSION(1,0,0)

#define BNI_CCOUNT(a) (sizeof(a) / sizeof((a)[0]))

/* BNI constant types */
#define BNI_TYPE_INT	 1
#define BNI_TYPE_REAL	2
#define BNI_TYPE_BOOL	3
#define BNI_TYPE_STRING  4
//#define BNI_TYPE_OBJECT  5

/**
 * @struct bntypeinfo
 * @brief native define information
 */
typedef struct bntypeinfo {
	const char *name;							/**< name */
	int type;									/**< type */
	union tvalue {
		bint i;									/**< i */
		breal r;								/**< r */
		bbool b;								/**< b */
		const char *s;							/**< s */
//		const void *o;							/**< o */
#ifdef __cplusplus
		BE_CONSTEXPR tvalue(bint v) : i(v) {}	/**< i */
		BE_CONSTEXPR tvalue(breal v) : r(v) {}	/**< r */
		BE_CONSTEXPR tvalue(bbool v) : b(v) {}	/**< b */
		BE_CONSTEXPR tvalue(const char *v) : s(v) {} /**< s */
//		BE_CONSTEXPR tvalue(const void *v) : o(v) {} /**< o */
#endif
	} v; /**< v */
#ifdef __cplusplus
	BE_CONSTEXPR bntypeinfo(const char *name, bint v) :
		name(name), type(BNI_TYPE_INT), v(bint(v)) {}

	BE_CONSTEXPR bntypeinfo(const char *name, breal v) :
		name(name), type(BNI_TYPE_REAL), v(v) {}

	BE_CONSTEXPR bntypeinfo(const char *name, bbool v) :
		name(name), type(BNI_TYPE_BOOL), v(v) {}

	BE_CONSTEXPR bntypeinfo(const char *name, const char *v) :
		name(name), type(BNI_TYPE_STRING), v(v) {}

//	BE_CONSTEXPR bntypeinfo(const char *name, int _tpye, const void *v) :
//		name(name), type(_tpye), v(v) {}
#endif
} bntypeinfo;

#ifdef __cplusplus
#if __cplusplus >= 201103L
#define BNI_CAST(type, value) static_cast<type>(value)
#else
#define BNI_CAST(type, value) ((type)(value))
#endif

#define BNI_TYPEINFO_INT(n, value) \
	{ (n), BNI_CAST(bint, value) }

#define BNI_TYPEINFO_REAL(n, value) \
	{ (n), BNI_CAST(breal, value) }

#define BNI_TYPEINFO_BOOL(n, value) \
	{ (n), BNI_CAST(bbool, value) }

#define BNI_TYPEINFO_STRING(n, value) \
	{ (n), (value) }
#else
#define BNI_TYPEINFO_INT(n, value) \
	{ .name = (n), .type = BNI_TYPE_INT, .v.i = ((bint)(value)) }

#define BNI_TYPEINFO_REAL(n, value) \
	{ .name = (n), .type = BNI_TYPE_REAL, .v.r = ((breal)(value)) }

#define BNI_TYPEINFO_BOOL(n, value) \
	{ .name = (n), .type = BNI_TYPE_BOOL, .v.b = ((bbool)(value)) }

#define BNI_TYPEINFO_STRING(n, value) \
	{ .name = (n), .type = BNI_TYPE_STRING, .v.s = (value) }
#endif

/**
 * BNI library information.
 *
 * struct_size must be set to sizeof(BNIInfo).
 * Loaders must check struct_size before accessing fields
 * introduced in later ABI versions.
 *
 * export_count specifies the exact number of entries in exports.
 * The exports array does not need a terminating sentinel.
 *
 * initialize is called once after successful loading.
 * finalize is called once when the library is released,
 * provided initialization succeeded.
 */
typedef struct BNIInfo {
	uint32_t abi_version;
	size_t struct_size;

	/* Required module information */
	const char *name;

	/* Exported functions */
	size_t export_count;
	const bnfuncinfo *exports;

	/* Exported constants */
	size_t constant_count;
	const bntypeinfo *constants;

	/* Optional lifecycle callbacks */
	int  (BNICALL *initialize)(bvm *vm);
	void (BNICALL *finalize)(bvm *vm);

	/* Optional extended metadata */
	const char *version_string;
	uint32_t version;

	const char *author;

	size_t contributors_count;
	const char **contributors;
} BNIInfo;

/* Function pointer used by the BNI loader. */
typedef const BNIInfo* (BNICALL *BNIGetInfo)(void);

typedef struct {
	const char *name;
	BNIGetInfo getInfo;
} BNIStaticLibrary;

#if BE_USE_STATIC_BNI
#define BNI_GET_INFO_SYMBOL(MODULE) Berry_GetInfo_##MODULE

BNIEXPORT const BNIInfo* BNICALL bni_static_get_info(const char *name);
#else
#define BNI_GET_INFO_SYMBOL(MODULE) Berry_GetInfo

/* Entry point implemented by each native BNI library. */
BNIEXPORT const BNIInfo* BNICALL Berry_GetInfo(void);
#endif

#define BNI_DECLARE_GET_INFO(MODULE) extern const BNIInfo* BNICALL BNI_GET_INFO_SYMBOL(MODULE)(void)
/* Define a native library information entry point. */
#define BNI_DEFINE_GET_INFO(MODULE) BNIEXPORT const BNIInfo* BNICALL BNI_GET_INFO_SYMBOL(MODULE)(void)

#ifdef __cplusplus
}
#endif

#endif