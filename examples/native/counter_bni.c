#include "bni.h"

static bint counter = 0;

static int l_increment(bvm *vm)
{
	(void)vm;

	++counter;
	be_pushint(vm, counter);

	be_return(vm);
}

static int l_get(bvm *vm)
{
	be_pushint(vm, counter);
	be_return(vm);
}

static int l_reset(bvm *vm)
{
	counter = 0;
	be_pushint(vm, counter);
	be_return(vm);
}

static int l_initialize(bvm *vm)
{
	(void)vm;
	counter = 0;
	return 0;
}

static void l_finalize(bvm *vm)
{
	(void)vm;
	counter = 0;
}

static const bnfuncinfo exports[] = {
	{"increment", l_increment},
	{"get",       l_get},
	{"reset",     l_reset},
};

static const BNIInfo info = {
	.abi_version = BNI_ABI_VERSION,
	.struct_size = sizeof(BNIInfo),

	.version_string = "0.0.1",
	.version = BNI_MAKE_VERSION(0,0,1),
	.name = "counter",
	.author = "MrR736",

	.export_count = BNI_CCOUNT(exports),
	.exports = exports,

	.initialize = l_initialize,
	.finalize = l_finalize
};

BNIEXPORT const BNIInfo *BNICALL Berry_GetInfo(void)
{
	return &info;
}
