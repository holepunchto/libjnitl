#include <assert.h>
#include <jnitl/std.h>
#include <stdlib.h>
#include <string.h>

static void
thrower(java_env_t env, java_object_t<"Thrower"> receiver) {
  java_class_t<"java/lang/Integer">(env).get_static_method<void()>("doesNotExist");
}

int
main() {
  auto class_path = getenv("TEST_CLASS_PATH");

  assert(class_path != nullptr);

  auto [vm, env] = java_vm_t::create(std::vector<std::string>{std::string("-Djava.class.path=") + class_path});

  auto thrower_class = java_class_t<"Thrower">(env);

  thrower_class.register_natives(java_native_method_t<thrower>("thrower"));

  auto call = thrower_class.get_static_method<void()>("thrower");

  bool caught = false;

  try {
    call();
  } catch (const std::invalid_argument &error) {
    caught = true;

    assert(strstr(error.what(), "NoSuchMethodError") != nullptr);
  }

  assert(caught);
}
