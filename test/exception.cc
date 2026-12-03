#include <assert.h>
#include <jnitl/std.h>
#include <string.h>

int
main() {
  auto [vm, env] = java_vm_t::create();

  JNIEnv *jenv = env;

  auto integer_class = java_class_t<"java/lang/Integer">(env);

  auto parse_int = integer_class.get_static_method<int(std::string)>("parseInt");

  bool caught = false;

  try {
    parse_int("not a number");
  } catch (const std::invalid_argument &error) {
    caught = true;

    assert(strstr(error.what(), "NumberFormatException") != nullptr);
  }

  assert(caught);
  assert(jenv->ExceptionCheck() == JNI_FALSE);

  assert(parse_int("42") == 42);

  auto char_at = java_class_t<"java/lang/String">(env).get_method<char16_t(int)>("charAt");

  caught = false;

  try {
    char_at(java_string_t(env, "abc"), 3);
  } catch (const std::out_of_range &error) {
    caught = true;

    assert(strstr(error.what(), "StringIndexOutOfBoundsException") != nullptr);
  }

  assert(caught);
  assert(jenv->ExceptionCheck() == JNI_FALSE);
}
