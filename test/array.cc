#include <assert.h>
#include <jnitl.h>
#include <string.h>

int
main() {
  int err;

  java_vm_t vm;
  java_env_t env;
  err = java_vm_t::create(vm, env);
  assert(err == JNI_OK);

  auto to_string = java_class_t<"java/util/Arrays">(env).get_static_method<java_string_t(java_array_t<int>)>("toString");

  java_array_t<int> array(env, 3);

  int values[] = {1, 2, 3};
  array.copy_from(values, 3);

  assert(strcmp(to_string(array).c_str(), "[1, 2, 3]") == 0);

  array[1] = 42;
  array.commit();

  assert(strcmp(to_string(array).c_str(), "[1, 42, 3]") == 0);

  int copy[2];
  array.copy_to(copy, 2, 1);

  assert(copy[0] == 42);
  assert(copy[1] == 3);

  auto value_of = java_class_t<"java/lang/String">(env).get_static_method<java_string_t(java_array_t<char16_t>)>("valueOf");

  java_array_t<char16_t> chars(env, 2);

  chars.copy_from(u"hi", 2);

  assert(strcmp(value_of(chars).c_str(), "hi") == 0);
}
