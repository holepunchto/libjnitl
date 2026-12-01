#include <assert.h>
#include <jnitl.h>

int
main() {
  int err;

  java_vm_t vm;
  java_env_t env;
  err = java_vm_t::create(vm, env);
  assert(err == JNI_OK);

  auto integer_class = java_class_t<"java/lang/Integer">(env);

  auto parse_int = integer_class.get_static_method<int(const char *)>("parseInt");

  assert(integer_class.apply(parse_int, "42") == 42);
}
