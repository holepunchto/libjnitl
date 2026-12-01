#include <assert.h>
#include <jnitl.h>

int
main() {
  int err;

  java_vm_t vm;
  java_env_t env;
  err = java_vm_t::create(vm, env);
  assert(err == JNI_OK);

  auto short_class = java_class_t<"java/lang/Short">(env);

  auto parse_short = short_class.get_static_method<short(const char *)>("parseShort");

  assert(parse_short("1000") == 1000);
}
