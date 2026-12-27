/*
 * BNI - Berry Native Interface
 * ESP32 Static Module Registry
 */

#include "bni.h"

#if BE_USE_STATIC_BNI
#include <string.h>

extern const BNIStaticLibrary __bni_libraries[];
extern const size_t __bni_libraries_len;

// Find and retrieve a registered native module.
BNIEXPORT const BNIInfo* BNICALL bni_static_get_info(const char *name) {
	if (name == NULL || name[0] == '\0') return NULL;
	for (size_t i = 0; i < __bni_libraries_len; ++i) {
		if (__bni_libraries[i].name != NULL &&
			__bni_libraries[i].getInfo != NULL &&
			strcmp(name, __bni_libraries[i].name) == 0) {
			return __bni_libraries[i].getInfo();
		}
	}
	return NULL;
}

#endif /* BE_USE_STATIC_BNI */
