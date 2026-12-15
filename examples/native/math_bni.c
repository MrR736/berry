#include "bni.h"
#include <math.h>

#ifndef M_PI
#define M_PI    3.14159265358979323846
#endif

#ifndef M_E
#define M_E     2.7182818284590452354
#endif

#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880
#endif

static int l_add(bvm *vm) {
	if (be_top(vm) < 2 || !be_isint(vm, 1) || !be_isint(vm, 2)) {
		be_raise(vm, "type_error", "add() expects two integers");
		return 0;
	}

	bint a = be_toint(vm, 1);
	bint b = be_toint(vm, 2);

	be_pushint(vm, a + b);
	be_return(vm);
}

static int l_subtract(bvm *vm) {
	if (be_top(vm) < 2 || !be_isint(vm, 1) || !be_isint(vm, 2)) {
		be_raise(vm, "type_error", "subtract() expects two integers");
		return 0;
	}

	bint a = be_toint(vm, 1);
	bint b = be_toint(vm, 2);

	be_pushint(vm, a - b);
	be_return(vm);
}

static int l_multiply(bvm *vm) {
	if (be_top(vm) < 2 || !be_isint(vm, 1) || !be_isint(vm, 2)) {
		be_raise(vm, "type_error", "multiply() expects two integers");
		return 0;
	}

	bint a = be_toint(vm, 1);
	bint b = be_toint(vm, 2);

	be_pushint(vm, a * b);
	be_return(vm);
}

static int l_divide(bvm *vm) {
	if (be_top(vm) < 2 || !be_isint(vm, 1) || !be_isint(vm, 2)) {
		be_raise(vm, "type_error", "divide() expects two integers");
		return 0;
	}

	bint a = be_toint(vm, 1);
	bint b = be_toint(vm, 2);

	if (b == 0) {
		be_raise(vm, "value_error", "division by zero");
		be_return_nil(vm);
	}

	be_pushint(vm, a / b);
	be_return(vm);
}

static const bnfuncinfo exports[] = {
	{"add",      l_add},
	{"subtract", l_subtract},
	{"multiply", l_multiply},
	{"divide",   l_divide}
};

/* Native constants */
static const bntypeinfo constants[] = {
	BNI_TYPEINFO_REAL("pi",M_PI),
	BNI_TYPEINFO_REAL("e",M_E),
	BNI_TYPEINFO_REAL("sqrt2",M_SQRT2),
	BNI_TYPEINFO_INT("answer",42),
	BNI_TYPEINFO_BOOL("enabled",btrue),
	BNI_TYPEINFO_STRING("description","Native Berry math module")
};

static const char *contributors[] = {
	"Contributor1",
	"Contributor2",
	"Contributor3",
};

static const BNIInfo info = {
	.abi_version = BNI_ABI_VERSION,
	.struct_size = sizeof(BNIInfo),

	.version_string = "0.0.1",
	.version = BNI_MAKE_VERSION(0, 0, 1),
	.name = "math",
	.author = "MrR736",

	.export_count = BNI_CCOUNT(exports),
	.exports = exports,

	.constant_count = BNI_CCOUNT(constants),
	.constants = constants,

	.contributors_count = BNI_CCOUNT(contributors),
	.contributors = contributors,

	.initialize = NULL,
	.finalize = NULL,
};

BNIEXPORT const BNIInfo* BNICALL Berry_GetInfo(void) {
	return &info;
}