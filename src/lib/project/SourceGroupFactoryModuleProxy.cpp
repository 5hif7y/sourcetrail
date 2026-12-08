#include "SourceGroupFactoryModuleProxy.h"

#include "SourceGroupProxy.h"
#include "SourceGroupSettings.h"
#include "SourceGroupTypeRegistry.h"

bool SourceGroupFactoryModuleProxy::supports(SourceGroupType type) const
{
	st::source_group::SourceGroupTypeDescriptor descriptor;
	return st::source_group::SourceGroupTypeRegistry::instance().find(type, descriptor) &&
		descriptor.delegatesToCli;
}

std::shared_ptr<SourceGroup> SourceGroupFactoryModuleProxy::createSourceGroup(
	std::shared_ptr<SourceGroupSettings> settings) const
{
	return std::shared_ptr<SourceGroup>(new SourceGroupProxy(settings));
}
