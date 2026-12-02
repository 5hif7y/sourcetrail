#include "project/SourceGroupFactoryModuleCxx.h"
#include "CxxPluginStatic.h"
#include "LanguagePackageCxx.h"

#include "LanguagePackageManager.h"
#include "PluginABI.h"
#include "PluginLanguageRegistration.h"
#include "SourceGroupFactory.h"

namespace
{
int apply(st_plugin_host_api* host)
{
	return st::plugin::LanguagePluginRegistration<
		SourceGroupFactoryModuleCxx,
		LanguagePackageCxx>::apply(host);
}
}	 // namespace

extern "C" ST_PLUGIN_EXPORT const st_plugin_descriptor* sourcetrail_plugin_descriptor()
{
	static const st_plugin_descriptor descriptor = {
		ST_PLUGIN_ABI_VERSION,
		{ST_PLUGIN_ABI_VERSION, "cxx", "1.0.0", "C/C++ language", nullptr, 0, 0},
		apply,
	};
	return &descriptor;
}

// Kept for hosts that predate the C ABI v1 descriptor.
extern "C" ST_PLUGIN_EXPORT void sourcetrail_plugin_init()
{
	SourceGroupFactory::getInstance()->addModule(std::make_shared<SourceGroupFactoryModuleCxx>());
	LanguagePackageManager::getInstance()->addPackage(std::make_shared<LanguagePackageCxx>());
}

// Registration for executables that link the plugin statically
// (SOURCETRAIL_STATIC_CRT builds, see CxxPluginStatic.h).
void registerCxxPluginStatic()
{
	static const bool registered = []() {
		SourceGroupFactory::getInstance()->addModule(std::make_shared<SourceGroupFactoryModuleCxx>());
		LanguagePackageManager::getInstance()->addPackage(std::make_shared<LanguagePackageCxx>());
		return true;
	}();
	(void)registered;
}
