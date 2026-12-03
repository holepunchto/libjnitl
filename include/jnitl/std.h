#pragma once

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <jnitl.h>

static inline void
java__throw_invalid_argument(JNIEnv *env, const char *message) {
#if JAVA__EXCEPTIONS
  throw std::invalid_argument(message);
#else
  auto clazz = env->FindClass("java/lang/IllegalArgumentException");

  if (clazz == nullptr) return;

  env->ThrowNew(clazz, message);

  env->DeleteLocalRef(clazz);
#endif
}

template <>
struct java__std_t<void> {
  using options_t = std::vector<std::string>;

  template <typename T>
  static std::vector<T>
  slice(const java_array_t<T> &array, size_t start, size_t count) {
    if (count == java_array_t<T>::npos) count = array.size() - start;

    std::vector<T> result(count);

    array.copy_to(result, start);

    return result;
  }

  static std::optional<java_vm_t>
  get_created() {
    java_vm_t vm;

    if (java_vm_t::get_created(vm) != JNI_OK) return std::nullopt;

    return vm;
  }

  static std::pair<java_vm_t, java_env_t>
  create(const options_t &options) {
    std::vector<JavaVMOption> vm_options;

    vm_options.reserve(options.size());

    for (const auto &option : options) {
      vm_options.push_back({const_cast<char *>(option.c_str())});
    }

    java_vm_t vm;
    java_env_t env;

    int err = java_vm_t::create(vm, env, vm_options.data(), vm_options.size());

#if JAVA__EXCEPTIONS
    if (err != JNI_OK) throw std::invalid_argument("Could not create VM");
#else
    (void) err;
#endif

    return std::pair(std::move(vm), std::move(env));
  }

  static std::optional<java_env_t>
  get_env(const java_vm_t &vm) {
    java_env_t env;

    if (vm.get_env(env) != JNI_OK) return std::nullopt;

    return env;
  }
};

template <typename T>
struct java_type_info_t<std::vector<T>> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "[" + java_type_info_t<T>::signature;
};

template <typename T, size_t N>
struct java_type_info_t<std::array<T, N>> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "[" + java_type_info_t<T>::signature;
};

template <>
struct java_type_info_t<std::string> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "Ljava/lang/String;";

  static jobject
  marshall(JNIEnv *env, const std::string &value) {
    if (value.find('\0') != std::string::npos) {
      java__throw_invalid_argument(env, "Could not marshall a string containing a NUL");

      return nullptr;
    }

    return java_check_exception(env, env->NewStringUTF(value.c_str()));
  }

  static std::string
  unmarshall(JNIEnv *env, const jobject &value) {
    if (value == nullptr) {
      java__throw_invalid_argument(env, "Could not unmarshall null as a string");

      return std::string();
    }

    auto chars = java_check_exception(env, env->GetStringUTFChars(reinterpret_cast<jstring>(value), nullptr));

    if (chars == nullptr) return std::string();

    std::string result(chars);

    env->ReleaseStringUTFChars(reinterpret_cast<jstring>(value), chars);

    return result;
  }
};

template <typename T>
struct java_type_info_t<std::optional<T>> {
  static_assert(java_is_same<typename java_type_info_t<T>::type, jobject>, "Only a reference type can be optional");

  using type = jobject;

  static constexpr java_string_literal_t signature = java_type_info_t<T>::signature;

  static jobject
  marshall(JNIEnv *env, const std::optional<T> &value) {
    if (!value) return nullptr;

    return java_type_info_t<T>::marshall(env, *value);
  }

  static std::optional<T>
  unmarshall(JNIEnv *env, const jobject &value) {
    if (value == nullptr) return std::nullopt;

    return java_type_info_t<T>::unmarshall(env, value);
  }
};
