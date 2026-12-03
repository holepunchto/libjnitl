#include <assert.h>
#include <jnitl.h>

int
main() {
  int err;

  java_vm_t vm;
  java_env_t env;
  err = java_vm_t::create(vm, env);
  assert(err == JNI_OK);

  auto length = java_class_t<"java/lang/CharSequence">(env).get_method<int()>("length");

  java_string_t string(env, "Hello");

  assert(length(java_object_t<"java/lang/CharSequence">(string)) == 5);
}
