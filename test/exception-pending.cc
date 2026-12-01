#include <assert.h>
#include <jnitl.h>

int
main() {
  int err;

  JavaVMOption options[] = {{const_cast<char *>("-Xcheck:jni"), nullptr}};

  java_vm_t vm;
  java_env_t env;
  err = java_vm_t::create(vm, env, options, 1);
  assert(err == JNI_OK);

  JNIEnv *jenv = env;

  auto integer_class = java_class_t<"java/lang/Integer">(env);

  auto parse_int = integer_class.get_static_method<int(const char *)>("parseInt");

#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
  bool caught = false;

  try {
    parse_int("not a number");
  } catch (const java_exception_t &) {
    caught = true;
  }

  assert(caught);
#else
  assert(parse_int("not a number") == 0);

  assert(jenv->ExceptionCheck() == JNI_TRUE);

  jenv->ExceptionClear();

  auto missing = integer_class.get_static_method<int()>("doesNotExist");

  assert(jenv->ExceptionCheck() == JNI_TRUE);

  assert(missing() == 0);

  jenv->ExceptionClear();
#endif

  assert(jenv->ExceptionCheck() == JNI_FALSE);

  assert(parse_int("42") == 42);
}
