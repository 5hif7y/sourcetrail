#ifndef SOURCETRAIL_PLUGIN_EXPORT_H
#define SOURCETRAIL_PLUGIN_EXPORT_H

// The process-wide plugin host and profile registry live in the core, so that
// the executable, the core and the plugins share one of each. Same rules as
// SourcetrailLibExport.h, repeated here so that the standalone plugin tests,
// which only see this directory, can include the plugin headers.
#if defined(_WIN32) || defined(__CYGWIN__)
#	if !defined(SOURCETRAIL_SHARED)
#		define SOURCETRAIL_PLUGIN_HOST_API
#	elif defined(Sourcetrail_lib_EXPORTS)
#		define SOURCETRAIL_PLUGIN_HOST_API __declspec(dllexport)
#	else
#		define SOURCETRAIL_PLUGIN_HOST_API __declspec(dllimport)
#	endif
#else
#	define SOURCETRAIL_PLUGIN_HOST_API __attribute__((visibility("default")))
#endif

#endif	  // SOURCETRAIL_PLUGIN_EXPORT_H
