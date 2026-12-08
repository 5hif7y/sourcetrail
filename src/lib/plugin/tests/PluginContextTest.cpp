#include "PluginContext.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace st::plugin;

namespace
{
int s_failures = 0;

void check(bool condition, int line, const char* text)
{
	if (!condition)
	{
		std::fprintf(stderr, "FAIL line %d: %s\n", line, text);
		++s_failures;
	}
}
}	 // namespace

// Not assert: CI builds these tests in Release, where NDEBUG turns assert off
// and the checks would never run.
#define CHECK(condition) check(static_cast<bool>(condition), __LINE__, #condition)

int main()
{
	{
		Context context;
		std::vector<int> order;
		context.effect([&order]() {
			order.push_back(1);
			return [&order]() { order.push_back(-1); };
		});
		context.effect([&order]() {
			order.push_back(2);
			return [&order]() { order.push_back(-2); };
		});
		context.dispose();
		CHECK((order == std::vector<int>{1, 2, -2, -1}));
	}

	{
		Context root;
		root.provide<int>("answer", std::make_shared<int>(42));
		CHECK(root.require<int>("answer") == 42);

		Component child;
		child.id = "child";
		child.inject = {"answer"};
		child.apply = [](Context& context) {
			context.effect([]() { return []() {}; });
		};

		Fiber fiber = root.use(child);
		CHECK(fiber.active());
		CHECK(fiber.context() != nullptr);
		fiber.unload();
		CHECK(!fiber.active());
		CHECK(root.require<int>("answer") == 42);
	}

	{
		Context root;
		Component missing;
		missing.id = "missing";
		missing.inject = {"not-provided"};
		Fiber fiber = root.use(missing);
		CHECK(!fiber.active());
	}

	{
		Context root;
		root.provide<int>("number", std::make_shared<int>(7));
		const int before = root.require<int>("number");
		{
			Context child(&root);
			child.provide<int>("number", std::make_shared<int>(9));
			CHECK(child.require<int>("number") == 9);
		}
		CHECK(root.require<int>("number") == before);
	}

	{
		// find: null when missing or of another type, the provider's value
		// otherwise, also through a parent; null again once disposed.
		Context root;
		CHECK(root.find<int>("number") == nullptr);
		root.provide<int>("number", std::make_shared<int>(5));
		CHECK(root.find<int>("number") && *root.find<int>("number") == 5);
		CHECK(root.find<double>("number") == nullptr);
		Context child(&root);
		CHECK(child.find<int>("number") && *child.find<int>("number") == 5);
		root.dispose();
		CHECK(root.find<int>("number") == nullptr);
	}

	if (s_failures != 0)
	{
		std::fprintf(stderr, "%d check(s) failed\n", s_failures);
		return 1;
	}
	std::printf("plugin context tests passed\n");
	return 0;
}
