#include <assert.h>
#include <jnitl.h>

int
main() {
  int err;

  java_vm_t vm;
  java_env_t env;
  err = java_vm_t::create(vm, env);
  assert(err == JNI_OK);

  java_vm_t created;
  err = java_vm_t::get_created(created);
  assert(err == JNI_OK);

  assert(static_cast<JavaVM *>(created) == static_cast<JavaVM *>(vm));

  java_env_t current;
  err = created.get_env(current);
  assert(err == JNI_OK);

  assert(static_cast<JNIEnv *>(current) == static_cast<JNIEnv *>(env));
}
