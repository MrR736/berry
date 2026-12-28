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
		const BNIStaticLibrary *lib = &__bni_libraries[i];
		if (lib->name == NULL || lib->getInfo == NULL) continue;
		if (strcmp(name, lib->name) == 0) return lib->getInfo();
	}
	return NULL;
}

#endif /* BE_USE_STATIC_BNI */
