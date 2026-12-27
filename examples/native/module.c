#include "bni.h"

/* Native modules linked into the firmware. */
BNI_DECLARE_GET_INFO(counter);
BNI_DECLARE_GET_INFO(math);
BNI_DECLARE_GET_INFO(string);

/* Static module registry. */
const BNIStaticLibrary __bni_libraries[] = {
	{"counter-bni", BNI_GET_INFO_SYMBOL(counter)},
	{"math-bni",    BNI_GET_INFO_SYMBOL(math)},
	{"string-bni",  BNI_GET_INFO_SYMBOL(string)},
};

const size_t __bni_libraries_len = BNI_CCOUNT(__bni_libraries);