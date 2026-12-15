#include "bni.h"
#include <string.h>
#include <ctype.h>

static int l_strlen(bvm *vm)
{
	const char *str = be_tostring(vm, 1);

	be_pushint(vm, (bint)strlen(str));
	be_return(vm);
}

static int l_upper(bvm *vm)
{
	const char *str = be_tostring(vm, 1);
	size_t len = strlen(str);
	char buffer[1024];

	if (len >= sizeof(buffer)) {
		be_raise(vm, "value_error", "string too long");
		return 0;
	}

	for (size_t i = 0; i < len; ++i) {
		buffer[i] = (char)toupper((unsigned char)str[i]);
	}

	buffer[len] = '\0';

	be_pushstring(vm, buffer);
	be_return(vm);
}

static int l_lower(bvm *vm)
{
	const char *str = be_tostring(vm, 1);
	size_t len = strlen(str);
	char buffer[1024];

	if (len >= sizeof(buffer)) {
		be_raise(vm, "value_error", "string too long");
		return 0;
	}

	for (size_t i = 0; i < len; ++i) {
		buffer[i] = (char)tolower((unsigned char)str[i]);
	}

	buffer[len] = '\0';

	be_pushstring(vm, buffer);
	be_return(vm);
}

static const bnfuncinfo exports[] = {
	{"strlen", l_strlen},
	{"upper",  l_upper},
	{"lower",  l_lower},
};

static const BNIInfo info = {
	.abi_version = BNI_ABI_VERSION,
	.struct_size = sizeof(BNIInfo),

	.version_string = "0.0.1",
	.version = BNI_MAKE_VERSION(0,0,1),
	.name = "string",
	.author = "MrR736",

	.export_count = BNI_CCOUNT(exports),
	.exports = exports,

	.initialize = NULL,
	.finalize = NULL,
};

BNIEXPORT const BNIInfo *BNICALL Berry_GetInfo(void)
{
	return &info;
}
