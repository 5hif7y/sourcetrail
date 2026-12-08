#ifndef CXX_PLUGIN_STATIC_H
#define CXX_PLUGIN_STATIC_H

// The C/C++ language plugin is normally a DLL (sourcetrail_cxx_plugin) that the
// PluginManager loads from app/plugins. A SOURCETRAIL_STATIC_CRT build links it
// into the executables instead (SOURCETRAIL_CXX_PLUGIN_STATIC=1), because every
// module of a /MT process would get its own CRT. Those executables call this
// once, after PluginManager::loadPlugins. Calling it again does nothing.
void registerCxxPluginStatic();

#endif // CXX_PLUGIN_STATIC_H
