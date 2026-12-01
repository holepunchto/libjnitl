#include <assert.h>
#include <jnitl.h>
#include <stdio.h>
#include <stdlib.h>

static void
rethrower(java_env_t env, java_object_t<"Thrower"> receiver) {
  java_class_t<"Thrower">(env).get_static_method<void()>("fail")();
}

int
main() {
  int err;

  auto class_path = getenv("TEST_CLASS_PATH");

  assert(class_path != nullptr);

  char option[4096];
  snprintf(option, sizeof(option), "-Djava.class.path=%s", class_path);

  JavaVMOption options[] = {{option, nullptr}};

  java_vm_t vm;
  java_env_t env;
  err = java_vm_t::create(vm, env, options, 1);
  assert(err == JNI_OK);

  auto thrower_class = java_class_t<"Thrower">(env);

  thrower_class.register_natives(java_native_method_t<rethrower>("rethrower"));

  auto round_trip = thrower_class.get_static_method<bool()>("roundTrip");

  assert(round_trip());
}
