#ifndef SOURCETRAIL_CXX_EXPORT_H
#define SOURCETRAIL_CXX_EXPORT_H

#if defined(_WIN32) || defined(__CYGWIN__)
	#if defined(SOURCETRAIL_CXX_PLUGIN_STATIC) && SOURCETRAIL_CXX_PLUGIN_STATIC
		// Plugin linked into the executables (SOURCETRAIL_STATIC_CRT): no decoration.
		#define SOURCETRAIL_CXX_EXPORT
	#elif defined(Sourcetrail_lib_cxx_EXPORTS)
		#define SOURCETRAIL_CXX_EXPORT __declspec(dllexport)
	#else
		#define SOURCETRAIL_CXX_EXPORT __declspec(dllimport)
	#endif
#else
	#define SOURCETRAIL_CXX_EXPORT __attribute__((visibility("default")))
#endif

#endif // SOURCETRAIL_CXX_EXPORT_H
