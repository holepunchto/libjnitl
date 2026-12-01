#include <assert.h>
#include <jnitl.h>

int
main() {
  int err;

  java_vm_t vm;
  java_env_t env;
  err = java_vm_t::create(vm, env);
  assert(err == JNI_OK);

  JNIEnv *jenv = env;

  auto thread = java_thread_t::current_thread(env);

  auto class_loader = thread.get_context_class_loader();

  auto string_class = class_loader.load_class<"java/lang/String">();

  assert(jenv->IsSameObject(string_class, java_class_t<"java/lang/String">(env)));
}
