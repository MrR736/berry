#include "be_mem.h"
#include "berry.h"
#include "bni.h"

#if BE_USE_BNI_MODULE
#ifndef TASMOTA
#include "be_limits.h"	/* Tasmota's Berry does not ship this header */
#endif
#include <string.h>
#include <stdio.h>

#if !BE_USE_STATIC_BNI
#if defined(_WIN32)
#include <windows.h>

static void* be_dlopen(const char *file) {
	if (file == NULL) return NULL;
	SetLastError(ERROR_SUCCESS);
	return (void*)LoadLibraryA(file);
}

static void* be_dlsym(void *handle, const char *name) {
	if (handle == NULL || name == NULL) return NULL;
	SetLastError(ERROR_SUCCESS);
	return (void*)GetProcAddress((HMODULE)handle, name);
}

static int be_dlclose(void *handle) {
	return handle ? (FreeLibrary((HMODULE)handle) ? 0 : -1) : -1;
}

static char* be_dlerror(void) {
	static char error_message[BNI_ERROR_BUFFER_SIZE];

	DWORD error_code = GetLastError();
	if (error_code == ERROR_SUCCESS) return NULL;

	error_message[0] = '\0';
	if (FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,NULL,error_code,
		MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),error_message,(DWORD)sizeof(error_message),NULL) == 0) {
		snprintf(error_message, sizeof(error_message),"Windows loader error %lu",(unsigned long)error_code);
	}

	return error_message;
}
#else
#include <dlfcn.h>

static void* be_dlopen(const char *file) {
	return dlopen(file,RTLD_NOW | RTLD_LOCAL);
}

static void* be_dlsym(void *handle, const char *name) {
	return dlsym(handle,name);
}

static int be_dlclose(void *handle) {
	return dlclose(handle);
}

static char* be_dlerror(void) {
	return dlerror();
}
#endif
#endif

// Native library structure
typedef struct BNILibrary {
	struct BNILibrary *next;
	size_t refs; /* number of live Berry owner objects */
	bvm *vm;
#if !BE_USE_STATIC_BNI
	void *handle;
#endif
	const BNIInfo *info;

	size_t export_count;
	size_t constant_count;

	bbool initialized;
	bbool active;
} BNILibrary;

/*
 * Libraries currently loaded, one entry per (vm, info) pair, so that
 * initialize and finalize run once however often a module is loaded.
 */
static BNILibrary *bni_loaded = NULL;

static BNILibrary *bni_find(bvm *vm, const BNIInfo *info) {
	BNILibrary *lib;
	for (lib = bni_loaded; lib; lib = lib->next) {
		if (lib->vm == vm && lib->info == info) return lib;
	}
	return NULL;
}

static bbool bni_is_loaded(bvm *vm, const BNILibrary *ptr) {
	BNILibrary *lib;
	for (lib = bni_loaded; lib; lib = lib->next) {
		if (lib == ptr && lib->vm == vm) return btrue;
	}
	return bfalse;
}

static void bni_unlink(BNILibrary *ptr) {
	BNILibrary **link;
	for (link = &bni_loaded; *link; link = &(*link)->next) {
		if (*link == ptr) {
			*link = ptr->next;
			return;
		}
	}
}

#if BE_USE_STATIC_BNI
#define BNI_HAS_FIELD(info, field) (btrue)
#else
#define BNI_HAS_FIELD(info, field) ((info)->struct_size >= offsetof(BNIInfo, field) + sizeof(((BNIInfo*)0)->field))
#endif

#if !BE_USE_STATIC_BNI
/*
 * Library search directories
 *
 * These settings are process-global.
 */
static char bni_library_dirs[BNI_MAX_LIBRARY_DIRS][BNI_MAX_DIR_LENGTH] = {
	".",
#ifdef _WIN32
	".\\lib",
	".\\berry\\lib",
	"C:\\Windows\\System32\\berry\\lib",
#else
	"./lib",
	"./berry/lib",
#if defined(__APPLE__)
	"/opt/homebrew/lib/berry/lib",
#else
	"/lib/berry/lib",
#endif
	"/usr/lib/berry/lib",
	"/usr/local/lib/berry/lib",
	"/opt/berry/lib",
#endif
};

static size_t bni_library_dir_count = BNI_DEFAULT_LIBRARY_DIR_COUNT;
// static int bni_library_dirs_initialized = 0;

// Platform library naming
static int bni_has_library_suffix(const char *name) {
	if (!name) {
		return 0;
	}

#if defined(_WIN32) || defined(__APPLE__)
	size_t n = strlen(name);
#endif

#ifdef _WIN32
	return n >= 4 && strcmp(name + n - 4, ".dll") == 0;
#elif defined(__APPLE__)
	return n >= 6 && strcmp(name + n - 6, ".dylib") == 0;
#else
	/*
	 * Accept:
	 *   libfoo.so
	 *   libfoo.so.1
	 *   libfoo.so.1.2
	 *   libfoo.so.1.2.3
	 *   libfoo.so.1.2.3.4
	 */
	{
		const char *p = strstr(name, ".so");

		while (p) {
			if (p[3] == '\0' || p[3] == '.') return 1;
			p = strstr(p + 1, ".so");
		}
	}

	return 0;
#endif
}

static int bni_has_library_prefix(const char *name) {
#ifdef _WIN32
	(void)name;
	return 1;
#else
	return strncmp(name, "lib", 3) == 0;
#endif
}

static void bni_library_format(const char *dir,const char *name,char *output,size_t output_size) {
#ifdef _WIN32
	const char *prefix = "";
	const char *suffix = ".dll";
	const char sep = '\\';
#else
#if defined(__APPLE__)
	const char *suffix = ".dylib";
#else
	const char *suffix = ".so";
#endif
	const char *prefix = "lib";
	const char sep = '/';
#endif

	size_t d;
	size_t n;
	size_t p;
	size_t s;
	size_t total;
	int add_separator;
	int add_prefix;
	int add_suffix;
	char *out;

	if (!output || output_size == 0) return;

	output[0] = '\0';

	if (!name) return;

	if (!dir) dir = "";

	d = strlen(dir);
	n = strlen(name);
	p = strlen(prefix);
	s = strlen(suffix);

	add_separator = d > 0 && dir[d - 1] != '/' && dir[d - 1] != '\\';
	add_prefix = p > 0 && !bni_has_library_prefix(name);
	add_suffix = !bni_has_library_suffix(name);

	total = d + (size_t)add_separator + (add_prefix ? p : 0) + n + (add_suffix ? s : 0) + 1;

	if (total > output_size) return;

	out = output;

	if (d) {
		memcpy(out, dir, d);
		out += d;
	}

	if (add_separator) *out++ = sep;

	if (add_prefix) {
		memcpy(out, prefix, p);
		out += p;
	}

	memcpy(out, name, n);
	out += n;

	if (add_suffix) {
		memcpy(out, suffix, s);
		out += s;
	}

	*out = '\0';
}

static void bni_set_error(char *buffer,size_t buffer_size,const char *candidate,const char *error) {
	if (!buffer || buffer_size == 0) return;
	snprintf(buffer,buffer_size,"%s: %s",candidate ? candidate : "library",error ? error : "unknown dynamic loader error");
}

static void *bni_try_open(const char *candidate,char *error_buffer,size_t error_size) {
	be_dlerror();

	void *handle = be_dlopen(candidate);
	if (handle) return handle;

	const char *error = be_dlerror();
	bni_set_error(error_buffer, error_size, candidate, error);

	return NULL;
}

static void *bni_open_library(const char *name,char *error_buffer,size_t error_size) {
	void *handle;
	char candidate[BNI_MAX_PATH_LENGTH];
	size_t i;

	if (error_buffer && error_size) error_buffer[0] = '\0';

	if (!name || !*name) {
		bni_set_error(error_buffer,error_size,name,"empty library name");
		return NULL;
	}

	// An explicit path is always used exactly as supplied.
	if (strchr(name, '/') || strchr(name, '\\'))
		return bni_try_open(name, error_buffer, error_size);

	// Search configured directories.
	for (i = 0; i < bni_library_dir_count; ++i) {
		bni_library_format(bni_library_dirs[i],name,candidate,sizeof(candidate));
		if (!candidate[0]) continue;

		handle = bni_try_open(candidate, error_buffer, error_size);
		if (handle) return handle;
	}

	// Try the platform's default loader search path.
	bni_library_format("", name, candidate, sizeof(candidate));

	if (candidate[0]) {
		handle = bni_try_open(candidate, error_buffer, error_size);
		if (handle) return handle;
	}

	// Finally try the exact name.
	return bni_try_open(name, error_buffer, error_size);
}
#else
static const char *bni_basename(const char *path)
{
	if (!path) return NULL;

	const char *filename = path;
	const char *p;

	if ((p = strrchr(filename, '/')) != NULL)
		filename = p + 1;

	if ((p = strrchr(filename, '\\')) != NULL)
		filename = p + 1;

	return filename;
}

// p/i/l/o/libmy.so -> my
static const char *bni_library_reformat(const char *name)
{
	if (!name) return NULL;

	const char *filename = bni_basename(name);
	if (!filename || !filename[0]) return NULL;

	/* No extension: preserve the original filename. */
	const char *suffix = strrchr(filename, '.');
	if (!suffix || suffix == filename) return filename;

	/* Remove "lib" prefix once. */
	if (strncmp(filename, "lib", 3) == 0) filename += 3;

	suffix = strrchr(filename, '.');
	if (suffix == filename) return filename;

	static char buffer[BNI_MAX_PATH_LENGTH];

	size_t len = (size_t)(suffix - filename);
	if (len >= sizeof(buffer)) return NULL;

	memcpy(buffer, filename, len);
	buffer[len] = '\0';

	return buffer;
}
#endif

// Release native library resources
static void bni_release(BNILibrary *lib) {
	if (!lib || !lib->active) return;

	lib->active = bfalse;
	if (lib->initialized) {
		lib->initialized = bfalse;
		if (lib->info && BNI_HAS_FIELD(lib->info, finalize) && lib->info->finalize) {
			lib->info->finalize(lib->vm);
		}
	}

#if !BE_USE_STATIC_BNI
	if (lib->handle) {
		void *handle = lib->handle;
		lib->handle = NULL;
		be_dlclose(handle);
	}
#endif
}

static BNILibrary *get_bni_library(bvm *vm) {
	if (be_top(vm) < 1) {
		be_raise(vm, "type_error", "expected a BNI module");
		return NULL;
	}

	if (!be_getmember(vm, 1, BNI_OWNER_KEY)) {
		be_raise(vm, "value_error", "module is not a BNI module");
		return NULL;
	}

	BNILibrary *lib = (BNILibrary *)be_tocomptr(vm, -1);
	be_pop(vm, 1);

	if (!bni_is_loaded(vm, lib) || !lib->active) {
		be_raise(vm, "value_error", "module is not a BNI module");
		return NULL;
	}

	return lib;
}

// Berry GC destructor
static int m_bni_destroy(bvm *vm) {
	BNILibrary *lib = (BNILibrary *)be_tocomptr(vm, 1);

	if (lib && --lib->refs == 0) {
		bni_unlink(lib);
		bni_release(lib);
		be_os_free(lib);
	}

	be_return_nil(vm);
}

/*
 * Native function dispatcher
 *
 * Upvalue 0: library owner
 * Upvalue 1: export index
 */
static int m_bni_dispatch(bvm *vm) {
	be_getupval(vm, 0, 0);
	BNILibrary *lib = (BNILibrary *)be_tocomptr(vm, -1);
	be_pop(vm, 1);

	be_getupval(vm, 0, 1);

	if (!be_isint(vm, -1)) {
		be_pop(vm, 1);
		be_raise(vm, "io_error", "invalid BNI function reference");
		return 0;
	}

	bint index = be_toint(vm, -1);
	be_pop(vm, 1);

	if (!lib || !lib->active || index < 0 || (size_t)index >= lib->export_count) {
		be_raise(vm, "io_error", "BNI library is unloaded");
		return 0;
	}

	return lib->info->exports[index].function(vm);
}

// Push a BNI constant onto the Berry stack.
static int bni_push_constant(bvm *vm, const bntypeinfo *constant) {
	switch (constant->type) {

		case BNI_TYPE_INT:
			be_pushint(vm, constant->v.i);
			return 1;

		case BNI_TYPE_REAL:
			be_pushreal(vm, constant->v.r);
			return 1;

		case BNI_TYPE_BOOL:
			be_pushbool(vm, constant->v.b);
			return 1;

		case BNI_TYPE_STRING:
			if (!constant->v.s) {
				be_raise(vm, "value_error", "null BNI string constant");
				return 0;
			}

			be_pushstring(vm, constant->v.s);
			return 1;
/*
		case BNI_TYPE_OBJECT:
			if (!constant->v.o) {
				be_raise(vm, "value_error", "null BNI object constant");
				return 0;
			}

			be_pushvalue(vm, (bvalue*)constant->v.o);
			return 1;
*/
		default:
			be_raise(vm, "value_error", "unsupported BNI constant type");
			return 0;
	}
}

// bni.module(path)
static int m_bni_module(bvm *vm) {
	const BNIInfo *info;

	BNILibrary *lib;

	const char *path;

	size_t i;

	int module;
	int owner;
	int function;

	if (be_top(vm) < 1 || !be_isstring(vm, 1)) {
		be_raise(vm, "type_error","bni.module() expects a string path");
		return 0;
	}

	path = be_tostring(vm, 1);

#if !BE_USE_STATIC_BNI
	BNIGetInfo get_info;
	char dlerr[BNI_ERROR_BUFFER_SIZE];

	// Open library using configured search paths.
	void *handle = bni_open_library(path,dlerr,sizeof(dlerr));

	if (!handle) {
		be_raise(vm, "io_error",dlerr[0] ? dlerr : "cannot load library");
		return 0;
	}

	// Resolve Berry_GetInfo only.
	{
		union {
			void *object;
			BNIGetInfo function;
		} symbol;

#ifdef _WIN32
		symbol.object = be_dlsym(handle, "Berry_GetInfo");

		if (!symbol.object) {
			be_dlclose(handle);
			be_raise(vm, "io_error", "library does not export Berry_GetInfo");
			return 0;
		}
#else
		be_dlerror();

		symbol.object = be_dlsym(handle, "Berry_GetInfo");

		if (be_dlerror() || !symbol.object) {
			be_dlclose(handle);
			be_raise(vm, "io_error", "library does not export Berry_GetInfo");
			return 0;
		}
#endif

		get_info = symbol.function;
	}

	// Get library information.
	info = get_info();
#else
	info = bni_static_get_info(bni_library_reformat(path));

	if (!info) {
		be_raise(vm, "io_error", be_pushfstring(vm, "BNI module '%s' not found", path));
		return 0;
	}
#endif

	if (!info ||
		info->struct_size < offsetof(BNIInfo, struct_size) + sizeof(info->struct_size) ||
		!BNI_HAS_FIELD(info, abi_version) ||
		!BNI_HAS_FIELD(info, name) ||
		!BNI_HAS_FIELD(info, exports) ||
		!BNI_HAS_FIELD(info, export_count) ||
		!BNI_HAS_FIELD(info, constant_count) ||
		!BNI_HAS_FIELD(info, constants)) {
#if !BE_USE_STATIC_BNI
		be_dlclose(handle);
#endif
		be_raise(vm, "io_error", "invalid BNI library information");
		return 0;
	}

	if (info->abi_version != BNI_ABI_VERSION ||
		!info->name ||
		(info->export_count > 0 && !info->exports) ||
		info->export_count > BNI_MAX_EXPORTS ||
		info->constant_count > BNI_MAX_CONSTANTS ||
		(info->constant_count > 0 && !info->constants)) {
#if !BE_USE_STATIC_BNI
		be_dlclose(handle);
#endif
		be_raise(vm, "io_error", "incompatible BNI library");
		return 0;
	}

	for (i = 0; i < info->export_count; ++i) {
		size_t j;
		const bnfuncinfo *entry = &info->exports[i];

		if (!entry->name || !entry->function) {
#if !BE_USE_STATIC_BNI
			be_dlclose(handle);
#endif
			be_raise(vm, "io_error", "invalid BNI export");
			return 0;
		}

		if (strcmp(entry->name, BNI_OWNER_KEY) == 0) {
#if !BE_USE_STATIC_BNI
			be_dlclose(handle);
#endif
			be_raise(vm, "io_error", "BNI exports uses a reserved name");
			return 0;
		}

		for (j = 0; j < i; ++j) {
			if (strcmp(entry->name, info->exports[j].name) == 0) {
#if !BE_USE_STATIC_BNI
				be_dlclose(handle);
#endif
				be_raise(vm, "io_error", "duplicate BNI export name");
				return 0;
			}
		}
	}

	for (i = 0; i < info->constant_count; ++i) {
		size_t j;
		const bntypeinfo *constant = &info->constants[i];

		if (!constant->name || constant->name[0] == '\0') {
#if !BE_USE_STATIC_BNI
			be_dlclose(handle);
#endif
			be_raise(vm, "io_error", "invalid BNI constant name");
			return 0;
		}

		if (strcmp(constant->name, BNI_OWNER_KEY) == 0) {
#if !BE_USE_STATIC_BNI
			be_dlclose(handle);
#endif
			be_raise(vm, "io_error", "BNI constant uses a reserved name");
			return 0;
		}

		/* Check duplicate constants. */
		for (j = 0; j < i; ++j) {
			if (strcmp(constant->name, info->constants[j].name) == 0) {
#if !BE_USE_STATIC_BNI
				be_dlclose(handle);
#endif
				be_raise(vm, "io_error", "duplicate BNI constant name");
				return 0;
			}
		}

		/* Check collisions with functions. */
		for (j = 0; j < info->export_count; ++j) {
			if (strcmp(constant->name, info->exports[j].name) == 0) {
#if !BE_USE_STATIC_BNI
				be_dlclose(handle);
#endif
				be_raise(vm, "io_error", "BNI constant conflicts with function export");
				return 0;
			}
		}

		/* Validate type and value. */
		switch (constant->type) {
			case BNI_TYPE_INT:
			case BNI_TYPE_REAL:
			case BNI_TYPE_BOOL:
				break;

			case BNI_TYPE_STRING:
				if (!constant->v.s) {
#if !BE_USE_STATIC_BNI
					be_dlclose(handle);
#endif
					be_raise(vm, "io_error", "null BNI string constant");
					return 0;
				}
				break;

			default:
#if !BE_USE_STATIC_BNI
				be_dlclose(handle);
#endif
				be_raise(vm, "io_error", "unsupported BNI constant type");
				return 0;
		}
	}

	// Reuse the library if this VM already has it loaded.
	lib = bni_find(vm, info);

	if (lib) {
#if !BE_USE_STATIC_BNI
		/* The first load still holds its own handle. */
		be_dlclose(handle);
#endif
	} else {
		lib = be_os_malloc(sizeof(BNILibrary));

		if (!lib) {
#if !BE_USE_STATIC_BNI
			be_dlclose(handle);
#endif
			be_raise(vm, "memory_error", "out of memory");
			return 0;
		}

		memset(lib, 0, sizeof(BNILibrary));

		lib->vm = vm;
#if !BE_USE_STATIC_BNI
		lib->handle = handle;
#endif
		lib->info = info;
		lib->export_count = info->export_count;
		lib->constant_count = info->constant_count;
		lib->active = btrue;

		// Initialize native library.
		if (BNI_HAS_FIELD(info, initialize) && info->initialize) {
			if (info->initialize(vm) != 0) {
#if !BE_USE_STATIC_BNI
				be_dlclose(handle);
#endif
				be_os_free(lib);
				be_raise(vm, "io_error","BNI library initialization failed");
				return 0;
			}
		}

		lib->initialized = btrue;
		lib->next = bni_loaded;
		bni_loaded = lib;
	}

	// Create Berry module.
	be_newmodule(vm);

	module = be_absindex(vm, -1);

	be_setname(vm, module, info->name);

	// Create GC-managed owner object.
	be_newcomobj(vm, lib, m_bni_destroy);

	owner = be_absindex(vm, -1);
	++lib->refs;

	// Attach owner to module.
	be_pushvalue(vm, owner);

	if (!be_setmember(vm, module, BNI_OWNER_KEY)) {
		be_pop(vm, 1);
		be_raise(vm, "io_error","cannot attach BNI library owner");
		return 0;
	}

	be_pop(vm, 1);

	// Register exported native closures.
	for (i = 0; i < lib->export_count; ++i) {
		be_pushntvclosure(vm, m_bni_dispatch, 2);
		function = be_absindex(vm, -1);

		// Upvalue 0: library owner.
		be_pushvalue(vm, owner);
		be_setupval(vm, function, 0);
		be_pop(vm, 1);

		// Upvalue 1: export index.
		be_pushint(vm, (bint)i);
		be_setupval(vm, function, 1);
		be_pop(vm, 1);

		// Register function in module.
		if (!be_setmember(vm,module,info->exports[i].name)) {
			be_pop(vm, 1);
			be_raise(vm, "io_error","cannot register BNI export");
			return 0;
		}

		be_pop(vm, 1);
	}

	// Register exported constants.
	for (i = 0; i < lib->constant_count; ++i) {
		const bntypeinfo *constant = &info->constants[i];

		if (!bni_push_constant(vm, constant)) {
			return 0;
		}

		if (!be_setmember(vm, module, constant->name)) {
			be_pop(vm, 1);
			be_raise(vm, "io_error", "cannot register BNI constant");
			return 0;
		}

		be_pop(vm, 1);
	}

	// Remove temporary owner stack reference.
	be_pop(vm, 1);

	// Return module.
	be_return(vm);
}

/*
 * bni.unusemodule(module)
 *
 * Returns nil. The caller must assign the result:
 *
 * bni.unusemodule(module)
 *
 * Actual unloading happens after all references disappear
 * and Berry's GC finalizes the owner object.
 */
/*
static int m_bni_unusemodule(bvm *vm) {
	if (be_top(vm) < 1) {
		be_raise(vm, "type_error","bni.unload() expects a module");
		return 0;
	}

	be_pushnil(vm);
	be_return(vm);
}
*/

/*
 * bni.setlibrariesdirectory(path)
 *
 * Configure one library directory.
 */
static int m_bni_setlibrariesdirectory(bvm *vm) {
	if (be_top(vm) < 1 || !be_isstring(vm, 1)) {
		be_raise(vm, "type_error","setlibrariesdirectory() expects a string");
		return 0;
	}

#if !BE_USE_STATIC_BNI
	const char *dir = be_tostring(vm, 1);
	size_t len = strlen(dir);

	if (len >= BNI_MAX_DIR_LENGTH) {
		be_raise(vm, "value_error","library directory path too long");
		return 0;
	}

	bni_library_dir_count = 0;

	if (len > 0) {
		memcpy(bni_library_dirs[0], dir, len + 1);
		bni_library_dir_count = 1;
	}
#endif

	be_return_nil(vm);
}

/*
 * bni.setlibrariesdirectorys(paths)
 *
 * Configure multiple directories separated by semicolons.
 *
 * Example:
 * "/lib;/usr/lib;/path/mylibs"
 */
#if !BE_USE_STATIC_BNI
static int bni_validate_directories(const char *dirs,size_t *directory_count) {
	const char *start = dirs;
	const char *end;
	size_t count = 0;

	if (!dirs || !directory_count) return 0;

	while (1) {
		end = strchr(start, ';');
		size_t len = end ? (size_t)(end - start) : strlen(start);

		if (len > 0) {
			if (len >= BNI_MAX_DIR_LENGTH || count >= BNI_MAX_LIBRARY_DIRS) return 0;
			++count;
		}

		if (!end) break;
		start = end + 1;
	}

	*directory_count = count;
	return 1;
}

static int bni_copy_directories(const char *dirs) {
	const char *start = dirs;
	const char *end;
	size_t count = 0;

	while (1) {
		end = strchr(start, ';');
		size_t len = end ? (size_t)(end - start) : strlen(start);
		if (len > 0) {
			memcpy(bni_library_dirs[count],start,len);
			bni_library_dirs[count][len] = '\0';
			++count;
		}

		if (!end) break;
		start = end + 1;
	}

	bni_library_dir_count = count;
	return 1;
}
#endif

static int m_bni_setlibrariesdirectorys(bvm *vm) {
	if (be_top(vm) < 1 || !be_isstring(vm, 1)) {
		be_raise(vm, "type_error","setlibrariesdirectorys() expects a string");
		return 0;
	}

#if !BE_USE_STATIC_BNI
	const char *dirs;
	size_t count;


	dirs = be_tostring(vm, 1);

	if (!bni_validate_directories(dirs, &count)) {
		be_raise(vm, "value_error","too many or oversized library directories");
		return 0;
	}

	(void)count;

	bni_copy_directories(dirs);
#endif

	be_return_nil(vm);
}

// bni.addlibrarydirectory("/opt/mylibs")
static int m_bni_addlibrariesdirectory(bvm *vm) {
	if (be_top(vm) < 1 || !be_isstring(vm, 1)) {
		be_raise(vm, "type_error","addlibrarydirectory() expects a string");
		return 0;
	}

#if !BE_USE_STATIC_BNI
	const char *dir;
	size_t len;
	size_t i;

	dir = be_tostring(vm, 1);
	len = strlen(dir);

	if (len == 0) {
		be_raise(vm, "value_error","library directory cannot be empty");
		return 0;
	}

	if (len >= BNI_MAX_DIR_LENGTH) {
		be_raise(vm, "value_error","library directory path too long");
		return 0;
	}

	// Avoid duplicate directories.
	for (i = 0; i < bni_library_dir_count; ++i) {
		if (strcmp(bni_library_dirs[i], dir) == 0) {
			be_return_nil(vm);
		}
	}

	if (bni_library_dir_count >= BNI_MAX_LIBRARY_DIRS) {
		be_raise(vm, "value_error","maximum library directory count reached");
		return 0;
	}

	memcpy(bni_library_dirs[bni_library_dir_count],dir,len + 1);

	++bni_library_dir_count;
#endif

	be_return_nil(vm);
}

// bni.getlibrariesdirectorys()
// Returns: "/lib;/usr/lib;/path/mylibs" or "Static BNI enabled"
static int m_bni_getlibrariesdirectorys(bvm *vm) {

#if !BE_USE_STATIC_BNI
	size_t i;
	size_t total = 1; // Null terminator

	// Calculate required buffer size.
	for (i = 0; i < bni_library_dir_count; ++i) {
		total += strlen(bni_library_dirs[i]);
		if (i > 0) ++total; // ';'
	}

	// Allocate temporary buffer.
	char *buffer = be_os_malloc(total);

	if (!buffer) {
		be_raise(vm, "io_error", "out of memory");
		return 0;
	}

	char *p = buffer;

	for (i = 0; i < bni_library_dir_count; ++i) {
		size_t len = strlen(bni_library_dirs[i]);
		if (i > 0) *p++ = ';';
		memcpy(p, bni_library_dirs[i], len);
		p += len;
	}

	*p = '\0';

	// Push Berry string onto the VM stack.
	be_pushstring(vm, buffer);

	// Release temporary buffer.
	be_os_free(buffer);
#else
	be_pushstring(vm, "Static BNI enabled");
#endif
	be_return(vm);
}

static int m_bni_getlibrariesdirectorys_len(bvm *vm) {
	be_pushint(vm,
#if BE_USE_STATIC_BNI
		0
#else
		(bint)bni_library_dir_count
#endif
	);
	be_return(vm);
}

/*
 * bni.getversionstring(module)
 *
 * Returns the native library version string.
 */
static int m_bni_getversionstring(bvm *vm) {
	BNILibrary *lib = get_bni_library(vm);

	if (!lib) return 0;

	if (!BNI_HAS_FIELD(lib->info, version_string) || !lib->info->version_string) {
		be_raise(vm, "value_error","BNI library does not provide a version string");
		return 0;
	}

	be_pushstring(vm, lib->info->version_string);
	be_return(vm);
}

static int m_bni_getname(bvm *vm) {
	BNILibrary *lib = get_bni_library(vm);

	if (!lib) return 0;

	be_pushstring(vm, lib->info->name);
	be_return(vm);
}

static int m_bni_getauthor(bvm *vm) {
	BNILibrary *lib = get_bni_library(vm);

	if (!lib) return 0;

	if (BNI_HAS_FIELD(lib->info, author) && lib->info->author) be_pushstring(vm, lib->info->author);
	else be_pushnil(vm);
	be_return(vm);
}

static int bni_get_version(bvm *vm, uint32_t *version) {
	BNILibrary *lib = get_bni_library(vm);
	if (!lib || !version) return 0;
	if (!BNI_HAS_FIELD(lib->info, version)) return 0;
	*version = lib->info->version;
	return 1;
}

static int m_bni_getversion_major(bvm *vm) {
	uint32_t version;

	if (!bni_get_version(vm, &version)) {
		be_raise(vm, "value_error", "BNI library does not provide a version");
		return 0;
	}

	be_pushint(vm, (bint)BNI_GET_VERSION_MAJOR(version));
	be_return(vm);
}

static int m_bni_getversion_minor(bvm *vm) {
	uint32_t version;

	if (!bni_get_version(vm, &version)) {
		be_raise(vm, "value_error", "BNI library does not provide a version");
		return 0;
	}

	be_pushint(vm, (bint)BNI_GET_VERSION_MINOR(version));
	be_return(vm);
}

static int m_bni_getversion_patch(bvm *vm) {
	uint32_t version;

	if (!bni_get_version(vm, &version)) {
		be_raise(vm, "value_error", "BNI library does not provide a version");
		return 0;
	}

	be_pushint(vm, (bint)BNI_GET_VERSION_PATCH(version));
	be_return(vm);
}

// bni.getcontributor(module, index)
static int m_bni_getcontributor(bvm *vm) {
	bint i;
	size_t index;
	BNILibrary *lib;

	if (be_top(vm) < 2 || !be_isint(vm, 2)) {
		be_raise(vm, "type_error","getcontributor() expects an integer index");
		return 0;
	}

	i = be_toint(vm, 2);

	if (i < 0) {
		be_raise(vm, "value_error","contributor index must not be negative");
		return 0;
	}

	index = (size_t)i;

	lib = get_bni_library(vm);
	if (!lib) return 0;

	if (!BNI_HAS_FIELD(lib->info, contributors_count) || !BNI_HAS_FIELD(lib->info, contributors)) {
		be_pushnil(vm);
		be_return(vm);
	}

	if (lib->info->contributors_count > 0 && lib->info->contributors == NULL) {
		be_raise(vm, "value_error","invalid native module contributor metadata");
		return 0;
	}

	if (index >= lib->info->contributors_count) {
		be_pushnil(vm);
		be_return(vm);
	}

	if (lib->info->contributors[index]) be_pushstring(vm, lib->info->contributors[index]);
	else be_pushnil(vm);

	be_return(vm);
}

// bni.getcontributors(module)
// return "contributor1;contributor2"
static int m_bni_getcontributors(bvm *vm) {
	BNILibrary *lib;
	size_t i;
	size_t total_len = 0;
	char *buffer;
	char *p;

	lib = get_bni_library(vm);
	if (!lib) return 0;

	if (!BNI_HAS_FIELD(lib->info, contributors_count) ||
		!BNI_HAS_FIELD(lib->info, contributors)) {
		be_pushstring(vm, "");
		be_return(vm);
	}

	if (lib->info->contributors_count > 0 &&
		lib->info->contributors == NULL) {
		be_raise(vm, "value_error","invalid native module contributor metadata");
		return 0;
	}

	/* Calculate the required buffer size. */
	for (i = 0; i < lib->info->contributors_count; ++i) {
		const char *name = lib->info->contributors[i];

		if (name) {
			size_t len = strlen(name);

			if (len > SIZE_MAX - total_len) {
				be_raise(vm, "value_error",
						 "contributor metadata is too large");
				return 0;
			}

			total_len += len;
		}

		if (i > 0) {
			if (total_len == SIZE_MAX) {
				be_raise(vm, "value_error",
						 "contributor metadata is too large");
				return 0;
			}
			++total_len;
		}
	}

	if (total_len == SIZE_MAX) {
		be_raise(vm, "value_error",
				 "contributor metadata is too large");
		return 0;
	}

	buffer = be_os_malloc(total_len + 1);
	if (!buffer) {
		be_raise(vm, "memory_error", "out of memory");
		return 0;
	}

	/* Build the semicolon-separated string. */
	p = buffer;

	for (i = 0; i < lib->info->contributors_count; ++i) {
		const char *name = lib->info->contributors[i];

		if (i > 0) {
			*p++ = ';';
		}

		if (name) {
			size_t len = strlen(name);
			memcpy(p, name, len);
			p += len;
		}
	}

	*p = '\0';

	be_pushstring(vm, buffer);
	be_os_free(buffer);

	be_return(vm);
}

// bni.getcontributors_len(module)
static int m_bni_getcontributors_len(bvm *vm) {
	BNILibrary *lib = get_bni_library(vm);

	if (!lib) return 0;

	if (!BNI_HAS_FIELD(lib->info, contributors_count)) {
		be_pushint(vm, 0);
		be_return(vm);
	}

	bint count = (bint)lib->info->contributors_count;

#ifndef TASMOTA
	if (lib->info->contributors_count > (size_t)BINT_MAX) {
#else
	if (count < 0 || (size_t)count != lib->info->contributors_count) {
#endif
		be_raise(vm, "value_error", "too many contributors");
		return 0;
	}

	be_pushint(vm, count);
	be_return(vm);
}

#if !BE_USE_PRECOMPILED_OBJECT
be_native_module_attr_table(bni) {
	be_native_module_function("module", m_bni_module),
//	be_native_module_function("unusemodule", m_bni_unusemodule),
	be_native_module_function("setlibrariesdirectory", m_bni_setlibrariesdirectory),
	be_native_module_function("setlibrariesdirectorys", m_bni_setlibrariesdirectorys),
	be_native_module_function("addlibrariesdirectory", m_bni_addlibrariesdirectory),
	be_native_module_function("getlibrariesdirectorys", m_bni_getlibrariesdirectorys),
	be_native_module_function("getlibrariesdirectorys_len", m_bni_getlibrariesdirectorys_len),
	be_native_module_function("getversionstring", m_bni_getversionstring),

	be_native_module_function("getname", m_bni_getname),
	be_native_module_function("getauthor", m_bni_getauthor),

	be_native_module_function("getversion_major", m_bni_getversion_major),
	be_native_module_function("getversion_minor", m_bni_getversion_minor),
	be_native_module_function("getversion_patch", m_bni_getversion_patch),

	be_native_module_function("getcontributor", m_bni_getcontributor),
	be_native_module_function("getcontributors", m_bni_getcontributors),
	be_native_module_function("getcontributors_len", m_bni_getcontributors_len),

	// Short aliases
	be_native_module_function("load", m_bni_module),
//	be_native_module_function("unload", m_bni_unusemodule),
	be_native_module_function("setlibdir", m_bni_setlibrariesdirectory),
	be_native_module_function("setlibdirs", m_bni_setlibrariesdirectorys),
	be_native_module_function("addlibdir", m_bni_addlibrariesdirectory),
	be_native_module_function("getlibdirs", m_bni_getlibrariesdirectorys),
	be_native_module_function("getlibdirs_len", m_bni_getlibrariesdirectorys_len),
	be_native_module_function("getversion", m_bni_getversionstring),
};
be_define_native_module(bni, NULL);
#else
//	unusemodule, func(m_bni_unusemodule)
//	unload, func(m_bni_unusemodule)

/* @const_object_info_begin
module bni (scope: global, depend: BE_USE_BNI_MODULE) {
	module, func(m_bni_module)
	setlibrariesdirectory, func(m_bni_setlibrariesdirectory)
	setlibrariesdirectorys, func(m_bni_setlibrariesdirectorys)
	addlibrariesdirectory, func(m_bni_addlibrariesdirectory)
	getlibrariesdirectorys, func(m_bni_getlibrariesdirectorys)
	getlibrariesdirectorys_len, func(m_bni_getlibrariesdirectorys_len)
	getversionstring, func(m_bni_getversionstring)

	getname, func(m_bni_getname)
	getauthor, func(m_bni_getauthor)

	getversion_major, func(m_bni_getversion_major)
	getversion_minor, func(m_bni_getversion_minor)
	getversion_patch, func(m_bni_getversion_patch)

	getcontributor, func(m_bni_getcontributor)
	getcontributors, func(m_bni_getcontributors)
	getcontributors_len, func(m_bni_getcontributors_len)

	load, func(m_bni_module)
	setlibdir, func(m_bni_setlibrariesdirectory)
	setlibdirs, func(m_bni_setlibrariesdirectorys)
	addlibdir, func(m_bni_addlibrariesdirectory)
	getlibdirs, func(m_bni_getlibrariesdirectorys)
	getlibdirs_len, func(m_bni_getlibrariesdirectorys_len)
	getversion, func(m_bni_getversionstring)
}
@const_object_info_end */
#include "../generate/be_fixed_bni.h"
#endif

#endif
