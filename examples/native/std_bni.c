#include "bni.h"

#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <limits.h>
#include <stdint.h>

/*
 * std.printf(format, ...)
 *
 * Supported:
 *   %d %i	   signed integer
 *   %u %o %x %X unsigned integer
 *   %c		  character
 *   %f %F	   floating point
 *   %e %E	   scientific notation
 *   %g %G	   automatic floating-point format
 *   %s		  string
 *   %%		  literal %
 *
 * Supports:
 *   Flags:	  - + space # 0
 *   Width:	  numeric
 *   Precision:  numeric
 *
 * Does not support:
 *   Length modifiers supplied by Berry
 *   '*' width or precision
 *   Positional arguments
 *   %n
 *
 * Internally, integer conversions use ll modifiers to match
 * the long long arguments passed to snprintf().
 */

#define STD_PRINTF_BUFFER_SIZE 4096
#define STD_PRINTF_SPEC_SIZE   64
#define STD_PRINTF_MAX_WIDTH   4000
#define STD_PRINTF_MAX_PREC	 4000

static int std_is_digit(char c)
{
	return c >= '0' && c <= '9';
}

static int std_parse_number(
	const char **p,
	int *value
)
{
	int result = 0;

	while (std_is_digit(**p)) {
		int digit = **p - '0';

		if (result > (STD_PRINTF_MAX_WIDTH - digit) / 10) {
			return 0;
		}

		result = result * 10 + digit;
		++(*p);
	}

	*value = result;
	return 1;
}

static int std_build_spec(
	const char *start,
	const char *end,
	char conversion,
	int integer,
	char *spec,
	size_t spec_size
)
{
	size_t prefix_len = (size_t)(end - start);
	size_t extra = integer ? 2 : 0;
	size_t required = 1 + prefix_len + extra + 1 + 1;

	if (required > spec_size) {
		return 0;
	}

	spec[0] = '%';

	memcpy(spec + 1, start, prefix_len);

	if (integer) {
		spec[1 + prefix_len] = 'l';
		spec[2 + prefix_len] = 'l';
	}

	spec[1 + prefix_len + extra] = conversion;
	spec[2 + prefix_len + extra] = '\0';

	return 1;
}

static int l_printf(bvm *vm)
{
	const char *format;
	const char *p;

	int arg = 2;
	int argc = be_top(vm);

	size_t printed = 0;

	char spec[STD_PRINTF_SPEC_SIZE];
	char buffer[STD_PRINTF_BUFFER_SIZE];

	if (argc < 1 || !be_isstring(vm, 1)) {
		be_raise(
			vm,
			"type_error",
			"printf() expects a format string"
		);
		return 0;
	}

	format = be_tostring(vm, 1);
	p = format;

	while (*p) {

		/* Ordinary character */

		if (*p != '%') {

			if (putchar((unsigned char)*p) == EOF) {
				be_raise(vm, "io_error", "printf output failed");
				return 0;
			}

			++printed;
			++p;
			continue;
		}

		++p;

		/* Escaped percent */

		if (*p == '%') {

			if (putchar('%') == EOF) {
				be_raise(vm, "io_error", "printf output failed");
				return 0;
			}

			++printed;
			++p;
			continue;
		}

		if (*p == '\0') {
			be_raise(vm, "value_error", "incomplete printf format");
			return 0;
		}

		const char *start = p;

		/* Flags */

		while (*p && strchr("-+ #0", *p)) {
			++p;
		}

		/* Width */

		int width = 0;

		if (!std_parse_number(&p, &width)) {
			be_raise(vm, "value_error", "printf width too large");
			return 0;
		}

		/* Precision */

		int precision = 0;

		if (*p == '.') {
			++p;

			if (!std_parse_number(&p, &precision)) {
				be_raise(vm, "value_error", "printf precision too large");
				return 0;
			}
		}

		if (width > STD_PRINTF_MAX_WIDTH ||
			precision > STD_PRINTF_MAX_PREC) {
			be_raise(vm, "value_error", "printf width or precision too large");
			return 0;
		}

		/* Validate conversion */

		if (!*p || !strchr("diuoxXcfeEgGs", *p)) {
			be_raise(vm, "value_error", "invalid printf format");
			return 0;
		}

		char conversion = *p;

		int integer =
			conversion == 'd' ||
			conversion == 'i' ||
			conversion == 'u' ||
			conversion == 'o' ||
			conversion == 'x' ||
			conversion == 'X';

		if (!std_build_spec(
				start,
				p,
				conversion,
				integer,
				spec,
				sizeof(spec))) {

			be_raise(vm, "value_error", "printf format specifier too long");
			return 0;
		}

		if (arg > argc) {
			be_raise(vm, "value_error", "not enough printf arguments");
			return 0;
		}

		int n = -1;

		switch (conversion) {

			/* Signed integer */

			case 'd':
			case 'i': {

				if (!be_isint(vm, arg)) {
					be_raise(vm, "type_error", "printf integer expected");
					return 0;
				}

				long long value =
					(long long)be_toint(vm, arg);

				n = snprintf(
					buffer,
					sizeof(buffer),
					spec,
					value
				);

				break;
			}

			/* Unsigned integer */

			case 'u':
			case 'o':
			case 'x':
			case 'X': {

				if (!be_isint(vm, arg)) {
					be_raise(vm, "type_error", "printf integer expected");
					return 0;
				}

				unsigned long long value =
					(unsigned long long)be_toint(vm, arg);

				n = snprintf(
					buffer,
					sizeof(buffer),
					spec,
					value
				);

				break;
			}

			/* Character */

			case 'c': {

				if (!be_isint(vm, arg)) {
					be_raise(vm, "type_error", "printf character expected");
					return 0;
				}

				bint berry_value = be_toint(vm, arg);

				if (berry_value < INT_MIN || berry_value > INT_MAX) {
					be_raise(vm, "value_error", "printf character out of range");
					return 0;
				}

				int value = (int)berry_value;

				n = snprintf(
					buffer,
					sizeof(buffer),
					spec,
					value
				);

				break;
			}

			/* Floating point */

			case 'f':
			case 'F':
			case 'e':
			case 'E':
			case 'g':
			case 'G': {

				double value;

				if (be_isreal(vm, arg)) {
					value = (double)be_toreal(vm, arg);
				}
				else if (be_isint(vm, arg)) {
					value = (double)be_toint(vm, arg);
				}
				else {
					be_raise(vm, "type_error", "printf number expected");
					return 0;
				}

				n = snprintf(
					buffer,
					sizeof(buffer),
					spec,
					value
				);

				break;
			}

			/* String */

			case 's': {

				if (!be_isstring(vm, arg)) {
					be_raise(vm, "type_error", "printf string expected");
					return 0;
				}

				const char *value = be_tostring(vm, arg);

				n = snprintf(
					buffer,
					sizeof(buffer),
					spec,
					value
				);

				break;
			}
		}

		if (n < 0 || (size_t)n >= sizeof(buffer)) {
			be_raise(vm, "value_error", "printf output too long");
			return 0;
		}

		if (fwrite(buffer, 1, (size_t)n, stdout) != (size_t)n) {
			be_raise(vm, "io_error", "printf output failed");
			return 0;
		}

		printed += (size_t)n;

		++arg;
		++p;
	}

	if (fflush(stdout) == EOF) {
		be_raise(vm, "io_error", "printf flush failed");
		return 0;
	}

	if (printed > (size_t)((bint)-1 > 0 ? (bint)-1 : INT_MAX)) {
		be_raise(vm, "value_error", "printf return value out of range");
		return 0;
	}

	be_pushint(vm, (bint)printed);
	be_return(vm);
}

/* Native exports */

static const bnfuncinfo exports[] = {
	{ "printf", l_printf }
};

/* Module information */

static const BNIInfo info = {
	.abi_version = BNI_ABI_VERSION,
	.struct_size = sizeof(BNIInfo),

	.version_string = "0.0.1",
	.version = BNI_MAKE_VERSION(0, 0, 1),

	.name = "std",
	.author = "MrR736",

	.export_count = BNI_CCOUNT(exports),
	.exports = exports,

	.initialize = NULL,
	.finalize = NULL,
};

BNIEXPORT const BNIInfo* BNICALL Berry_GetInfo(void) {
	return &info;
}
