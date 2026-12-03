#include <assert.h>
#include <jnitl/std.h>
#include <optional>
#include <string>

int
main() {
  auto [vm, env] = java_vm_t::create();

  auto system_class = java_class_t<"java/lang/System">(env);

  auto get_property = system_class.get_static_method<std::optional<std::string>(std::string, std::optional<std::string>)>("getProperty");

  assert(get_property("no.such.property", std::nullopt) == std::nullopt);

  assert(get_property("no.such.property", "fallback") == "fallback");

  assert(get_property("java.version", std::nullopt)->size() > 0);
}
