#include <assert.h>
#include <jnitl/std.h>

int
main() {
  assert(java_vm_t::get_created() == std::nullopt);

  auto [vm, env] = java_vm_t::create();

  auto created = java_vm_t::get_created().value();

  assert(static_cast<JavaVM *>(created) == static_cast<JavaVM *>(vm));

  auto current = created.get_env().value();

  assert(static_cast<JNIEnv *>(current) == static_cast<JNIEnv *>(env));
}
