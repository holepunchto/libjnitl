#pragma once

#include <jni.h>
#include <stddef.h>
#include <stdint.h>

#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
#define JAVA__EXCEPTIONS 1
#else
#define JAVA__EXCEPTIONS 0
#endif

#if JAVA__EXCEPTIONS
#include <algorithm>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>
#endif

template <typename T>
struct java__remove_reference_t {
  using type = T;
};

template <typename T>
struct java__remove_reference_t<T &> {
  using type = T;
};

template <typename T>
struct java__remove_reference_t<T &&> {
  using type = T;
};

template <typename T>
constexpr typename java__remove_reference_t<T>::type &&
java__move(T &&value) noexcept {
  return static_cast<typename java__remove_reference_t<T>::type &&>(value);
}

template <typename T>
static inline void
java__swap(T &a, T &b) {
  T c = java__move(a);
  a = java__move(b);
  b = java__move(c);
}

template <typename T>
static inline void
java__accept(T) {}

template <typename A, typename B>
constexpr bool java_is_same = false;

template <typename A>
constexpr bool java_is_same<A, A> = true;

template <typename S>
concept java__c_string = requires(const S &value) {
  java__accept<const char *>(value.c_str());
  S(static_cast<const char *>(nullptr));
};

template <typename S, typename T>
concept java__span_of = requires(S &value) {
  java__accept<T *>(value.data());
  java__accept<size_t>(value.size());
};

template <typename = void>
struct java__std_t;

template <size_t N>
struct java_string_literal_t {
  constexpr java_string_literal_t(const char (&data)[N]) {
    for (size_t i = 0; i < N; i++) {
      data_[i] = data[i];
    }
  }

  constexpr operator const char *() const {
    return data_;
  }

  constexpr auto
  c_str() const {
    return data_;
  }

  char data_[N];
  static constexpr size_t size_ = N - 1;

  template <size_t P, size_t Q>
  friend constexpr auto
  operator+(const java_string_literal_t<P> &a, const java_string_literal_t<Q> &b);
};

template <size_t N, size_t M>
constexpr auto
operator+(const java_string_literal_t<N> &a, const java_string_literal_t<M> &b) {
  char result[N + M - 1];

  for (size_t i = 0; i < N - 1; i++) {
    result[i] = a.data_[i];
  }

  for (size_t i = 0; i < M - 1; i++) {
    result[N - 1 + i] = b.data_[i];
  }

  result[N + M - 2] = '\0';

  return java_string_literal_t<N + M - 1>(result);
}

template <size_t N, size_t M>
constexpr auto
operator+(const char (&a)[N], const java_string_literal_t<M> &b) {
  return java_string_literal_t<N>(a) + b;
}

template <size_t N, size_t M>
constexpr auto
operator+(const java_string_literal_t<N> &a, const char (&b)[M]) {
  return a + java_string_literal_t<M>(b);
}

template <size_t N>
constexpr auto
java__binary_name(java_string_literal_t<N> name) {
  for (auto &c : name.data_) {
    if (c == '/') c = '.';
  }

  return name;
}

struct java_value_t {
  java_value_t() : env_(nullptr) {}

  java_value_t(JNIEnv *env) : env_(env) {}

  java_value_t(java_value_t &&that) : java_value_t() {
    swap(that);
  }

  java_value_t(const java_value_t &that) {
    env_ = that.env_;
  }

  java_value_t &
  operator=(java_value_t that) {
    swap(that);

    return *this;
  }

  void
  swap(java_value_t &that) {
    java__swap(env_, that.env_);
  }

protected:
  JNIEnv *env_;
};

template <size_t N>
using java_class_name_t = java_string_literal_t<N>;

template <java_class_name_t, typename>
struct java_field_t;

template <java_class_name_t, typename>
struct java_method_t;

template <java_class_name_t, typename>
struct java_class_t;

template <java_class_name_t N>
struct java_object_t : java_value_t {
  static constexpr java_class_name_t name = N;

  java_object_t() : java_value_t(), handle_(nullptr) {}

  java_object_t(JNIEnv *env, jobject handle) : java_value_t(env), handle_(handle) {}

  java_object_t(decltype(nullptr)) : java_object_t() {}

  java_object_t(java_object_t &&that) : java_object_t() {
    swap(that);
  }

  java_object_t(const java_object_t &that) : java_object_t(that.env_, that.handle_) {}

  template <java_class_name_t M>
  explicit java_object_t(const java_object_t<M> &that) : java_object_t(that.env_, that.handle_) {}

  java_object_t &
  operator=(java_object_t that) {
    swap(that);

    return *this;
  }

  operator jobject() const {
    return handle_;
  }

  void
  swap(java_object_t &that) {
    java_value_t::swap(that);

    java__swap(handle_, that.handle_);
  }

  template <typename T>
  T
  get(const java_field_t<N, T> &field) const;

  template <typename T>
  void
  set(const java_field_t<N, T> &field, T value) const;

  template <typename... A>
  void
  apply(const java_method_t<N, void(A...)> &method, A... args) const;

  template <typename R, typename... A>
  R
  apply(const java_method_t<N, R(A...)> &method, A... args) const;

  template <typename T = java_object_t<N>>
  auto
  get_class() {
    return java_class_t<N, java_object_t<N>>(env_, env_->GetObjectClass(handle_));
  }

  template <typename T = java_object_t<N>>
  static auto
  get_class(JNIEnv *env) {
    return java_class_t<N, java_object_t<N>>(env);
  }

private:
  template <java_class_name_t>
  friend struct java_object_t;

  template <typename>
  friend struct java_local_ref_t;

  template <typename>
  friend struct java_global_ref_t;

  template <typename>
  friend struct java_weak_local_ref_t;

protected:
  jobject handle_;
};

template <typename T>
struct java_local_ref_t : T {
  java_local_ref_t() : T() {}

  java_local_ref_t(JNIEnv *env, jobject handle) : T(env, env->NewLocalRef(handle)) {}

  java_local_ref_t(const T &object) : java_local_ref_t(object.env_, object.handle_) {}

  java_local_ref_t(java_local_ref_t &&that) {
    this->swap(that);
  }

  java_local_ref_t(const java_local_ref_t &that) : java_local_ref_t(that.env_, that.handle_) {}

  ~java_local_ref_t() {
    if (this->handle_) this->env_->DeleteLocalRef(this->handle_);
  }

  java_local_ref_t &
  operator=(java_local_ref_t that) {
    this->swap(that);

    return *this;
  }
};

template <typename T>
struct java_global_ref_t : T {
  java_global_ref_t() : T() {}

  java_global_ref_t(JNIEnv *env, jobject handle) : T(env, env->NewGlobalRef(handle)) {}

  java_global_ref_t(const T &object) : java_global_ref_t(object.env_, object.handle_) {}

  java_global_ref_t(java_global_ref_t &&that) {
    this->swap(that);
  }

  java_global_ref_t(const java_global_ref_t &that) : java_global_ref_t(that.env_, that.handle_) {}

  ~java_global_ref_t() {
    if (this->handle_) this->env_->DeleteGlobalRef(this->handle_);
  }

  java_global_ref_t &
  operator=(java_global_ref_t that) {
    this->swap(that);

    return *this;
  }
};

template <typename T>
struct java_weak_global_ref_t : T {
  java_weak_global_ref_t() : T() {}

  java_weak_global_ref_t(JNIEnv *env, jobject handle) : T(env, env->NewWeakGlobalRef(handle)) {}

  java_weak_global_ref_t(const T &object) : java_weak_global_ref_t(object.env_, object.handle_) {}

  java_weak_global_ref_t(java_weak_global_ref_t &&that) {
    this->swap(that);
  }

  java_weak_global_ref_t(const java_weak_global_ref_t &that) : java_weak_global_ref_t(that.env_, that.handle_) {}

  ~java_weak_global_ref_t() {
    if (this->handle_) this->env_->DeleteWeakGlobalRef(this->handle_);
  }

  java_weak_global_ref_t &
  operator=(java_weak_global_ref_t that) {
    this->swap(that);

    return *this;
  }
};

using java_throwable_t = java_object_t<"java/lang/Throwable">;

struct java_global_ref_deleter_t {
  java_global_ref_deleter_t(JNIEnv *env) {
    env->GetJavaVM(&vm_);
  }

  void
  operator()(jobject handle) const {
    int err;

    JNIEnv *env;
    err = vm_->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6);

    if (err == JNI_OK) {
      env->DeleteGlobalRef(handle);

      return;
    }

#if defined(__ANDROID__)
    err = vm_->AttachCurrentThread(&env, nullptr);
#else
    err = vm_->AttachCurrentThread(reinterpret_cast<void **>(&env), nullptr);
#endif

    if (err != JNI_OK) return;

    env->DeleteGlobalRef(handle);

    vm_->DetachCurrentThread();
  }

private:
  JavaVM *vm_;
};

#if JAVA__EXCEPTIONS
static inline std::string
java_describe_throwable(JNIEnv *env, jthrowable error) {
  auto clazz = env->GetObjectClass(error);

  auto id = env->GetMethodID(clazz, "toString", "()Ljava/lang/String;");

  env->DeleteLocalRef(clazz);

  if (env->ExceptionCheck()) {
    env->ExceptionClear();

    return "Unknown Java exception";
  }

  auto handle = reinterpret_cast<jstring>(env->CallObjectMethod(error, id));

  if (env->ExceptionCheck()) {
    env->ExceptionClear();

    return "Unknown Java exception";
  }

  if (handle == nullptr) return "Unknown Java exception";

  auto chars = env->GetStringUTFChars(handle, nullptr);

  if (chars == nullptr) {
    env->ExceptionClear();

    env->DeleteLocalRef(handle);

    return "Unknown Java exception";
  }

  std::string description(chars);

  env->ReleaseStringUTFChars(handle, chars);

  env->DeleteLocalRef(handle);

  return description;
}

struct java_exception_t {
  java_exception_t(JNIEnv *env, jthrowable error) : error_(env->NewGlobalRef(error), java_global_ref_deleter_t(env)) {}

  operator jthrowable() const {
    return reinterpret_cast<jthrowable>(error_.get());
  }

  template <typename T = java_throwable_t>
  java_local_ref_t<T>
  get(JNIEnv *env) const {
    return java_local_ref_t<T>(env, error_.get());
  }

  template <java_class_name_t N>
  bool
  is_instance_of(JNIEnv *env) const;

  std::optional<std::string>
  message(JNIEnv *env) const;

private:
  std::shared_ptr<std::remove_pointer_t<jobject>> error_;
};

template <typename E>
struct java__exception_t : E, java_exception_t {
  java__exception_t(JNIEnv *env, jthrowable error)
      : E(java_describe_throwable(env, error)),
        java_exception_t(env, error) {}
};

static inline bool
java__is_instance_of(JNIEnv *env, jthrowable error, const char *class_name) {
  auto clazz = env->FindClass(class_name);

  if (clazz == nullptr) {
    env->ExceptionClear();

    return false;
  }

  auto result = env->IsInstanceOf(error, clazz);

  env->DeleteLocalRef(clazz);

  return result == JNI_TRUE;
}

template <typename E>
[[noreturn]] static inline void
java__throw_java_exception(JNIEnv *env, jthrowable error) {
  auto exception = java__exception_t<E>(env, error);

  env->DeleteLocalRef(error);

  throw exception;
}

[[noreturn]] static inline void
java__throw_java_exception(JNIEnv *env, jthrowable error) {
  if (
    java__is_instance_of(env, error, "java/lang/IllegalArgumentException") ||
    java__is_instance_of(env, error, "java/lang/NullPointerException") ||
    java__is_instance_of(env, error, "java/lang/ClassCastException") ||
    java__is_instance_of(env, error, "java/lang/NoSuchFieldError") ||
    java__is_instance_of(env, error, "java/lang/NoSuchMethodError")
  ) {
    java__throw_java_exception<std::invalid_argument>(env, error);
  }

  if (java__is_instance_of(env, error, "java/lang/IndexOutOfBoundsException")) {
    java__throw_java_exception<std::out_of_range>(env, error);
  }

  java__throw_java_exception<std::runtime_error>(env, error);
}

struct java_native_exception_t {
  jweak error;
  std::exception_ptr exception;
};

inline std::mutex java_native_exceptions_mutex;

inline std::vector<java_native_exception_t> java_native_exceptions;

static inline void
java_prune_native_exceptions(JNIEnv *env) {
  std::erase_if(java_native_exceptions, [env](const java_native_exception_t &entry) {
    if (env->IsSameObject(entry.error, nullptr) == JNI_FALSE) return false;

    env->DeleteWeakGlobalRef(entry.error);

    return true;
  });
}

static inline void
java_register_native_exception(JNIEnv *env, jthrowable error, std::exception_ptr exception) {
  std::lock_guard lock(java_native_exceptions_mutex);

  java_prune_native_exceptions(env);

  java_native_exceptions.push_back({env->NewWeakGlobalRef(error), std::move(exception)});
}

static inline std::exception_ptr
java_take_native_exception(JNIEnv *env, jthrowable error) {
  std::lock_guard lock(java_native_exceptions_mutex);

  java_prune_native_exceptions(env);

  auto entry = std::find_if(java_native_exceptions.begin(), java_native_exceptions.end(), [env, error](const java_native_exception_t &entry) {
    return env->IsSameObject(entry.error, error);
  });

  if (entry == java_native_exceptions.end()) return nullptr;

  auto exception = std::move(entry->exception);

  env->DeleteWeakGlobalRef(entry->error);

  java_native_exceptions.erase(entry);

  return exception;
}

static inline void
java_throw_native_exception(JNIEnv *env, const char *class_name, const char *message, std::exception_ptr exception) {
  auto clazz = env->FindClass(class_name);

  if (clazz == nullptr) return;

  auto err = env->ThrowNew(clazz, message);

  env->DeleteLocalRef(clazz);

  if (err != JNI_OK) return;

  auto error = env->ExceptionOccurred();

  env->ExceptionClear();

  java_register_native_exception(env, error, std::move(exception));

  env->Throw(error);

  env->DeleteLocalRef(error);
}

static inline void
java_throw_exception(JNIEnv *env) {
  auto exception = std::current_exception();

  try {
    throw;
  } catch (const java_exception_t &error) {
    env->Throw(error);
  } catch (const std::invalid_argument &error) {
    java_throw_native_exception(env, "java/lang/IllegalArgumentException", error.what(), exception);
  } catch (const std::out_of_range &error) {
    java_throw_native_exception(env, "java/lang/IndexOutOfBoundsException", error.what(), exception);
  } catch (const std::bad_alloc &error) {
    java_throw_native_exception(env, "java/lang/OutOfMemoryError", error.what(), exception);
  } catch (const std::exception &error) {
    java_throw_native_exception(env, "java/lang/RuntimeException", error.what(), exception);
  } catch (...) {
    java_throw_native_exception(env, "java/lang/RuntimeException", "Unknown native exception", exception);
  }
}
#endif

static inline bool
java_check_exception(JNIEnv *env) {
  if (env->ExceptionCheck() == JNI_FALSE) return false;

#if JAVA__EXCEPTIONS
  auto error = env->ExceptionOccurred();

  env->ExceptionClear();

  auto native_exception = java_take_native_exception(env, error);

  if (native_exception) {
    env->DeleteLocalRef(error);

    std::rethrow_exception(native_exception);
  }

  java__throw_java_exception(env, error);
#else
  return true;
#endif
}

template <typename T>
static inline T
java_check_exception(JNIEnv *env, T result) {
  java_check_exception(env);

  return result;
}

template <typename F>
static inline auto
java__try(JNIEnv *env, F fn) noexcept -> decltype(fn()) {
#if JAVA__EXCEPTIONS
  try {
    return fn();
  } catch (...) {
    java_throw_exception(env);

    return decltype(fn())();
  }
#else
  (void) env;

  return fn();
#endif
}

struct java_string_t : java_object_t<"java/lang/String"> {
  java_string_t() : java_object_t(), utf8_(nullptr) {}

  java_string_t(JNIEnv *env, jobject handle) : java_object_t(env, handle), utf8_(nullptr) {}

  java_string_t(JNIEnv *env, const char *value) : java_string_t(env, java_check_exception(env, env->NewStringUTF(value))) {}

  template <java__c_string S>
  java_string_t(JNIEnv *env, const S &value) : java_string_t(env, value.c_str()) {}

  java_string_t(java_string_t &&that) : java_string_t() {
    swap(that);
  }

  java_string_t(const java_string_t &that) : java_object_t(that), utf8_(nullptr) {}

  ~java_string_t() {
    if (utf8_) env_->ReleaseStringUTFChars(reinterpret_cast<jstring>(handle_), utf8_);
  }

  java_string_t &
  operator=(java_string_t that) {
    swap(that);

    return *this;
  }

  operator jstring() const {
    return reinterpret_cast<jstring>(handle_);
  }

  operator const char *() const {
    if (utf8_ == nullptr) utf8_ = java_check_exception(env_, env_->GetStringUTFChars(reinterpret_cast<jstring>(handle_), nullptr));

    return utf8_;
  }

  template <java__c_string S>
  operator S() const {
    return S(c_str());
  }

  void
  swap(java_string_t &that) {
    java_object_t::swap(that);

    java__swap(utf8_, that.utf8_);
  }

  const char *
  c_str() const {
    return static_cast<const char *>(*this);
  }

private:
  mutable const char *utf8_;
};

#if JAVA__EXCEPTIONS
template <java_class_name_t N>
inline bool
java_exception_t::is_instance_of(JNIEnv *env) const {
  auto clazz = java_check_exception(env, env->FindClass(N));

  auto result = env->IsInstanceOf(error_.get(), clazz);

  env->DeleteLocalRef(clazz);

  return result;
}

inline std::optional<std::string>
java_exception_t::message(JNIEnv *env) const {
  auto clazz = env->GetObjectClass(error_.get());

  auto id = env->GetMethodID(clazz, "getMessage", "()Ljava/lang/String;");

  env->DeleteLocalRef(clazz);

  java_check_exception(env);

  auto handle = java_check_exception(env, env->CallObjectMethod(error_.get(), id));

  if (handle == nullptr) return std::nullopt;

  std::string message(java_string_t(env, handle).c_str());

  env->DeleteLocalRef(handle);

  return message;
}
#endif

template <typename T>
struct java__jni_t {
  static constexpr auto call_method = &JNIEnv::CallObjectMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticObjectMethodA;
};

template <>
struct java__jni_t<void> {
  static constexpr auto call_method = &JNIEnv::CallVoidMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticVoidMethodA;
};

template <>
struct java__jni_t<bool> {
  using type = jboolean;
  using array_type = jbooleanArray;

  static constexpr auto call_method = &JNIEnv::CallBooleanMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticBooleanMethodA;
  static constexpr auto new_array = &JNIEnv::NewBooleanArray;
  static constexpr auto get_array_elements = &JNIEnv::GetBooleanArrayElements;
  static constexpr auto release_array_elements = &JNIEnv::ReleaseBooleanArrayElements;
  static constexpr auto get_array_region = &JNIEnv::GetBooleanArrayRegion;
  static constexpr auto set_array_region = &JNIEnv::SetBooleanArrayRegion;
};

template <>
struct java__jni_t<unsigned char> {
  using type = jbyte;
  using array_type = jbyteArray;

  static constexpr auto call_method = &JNIEnv::CallByteMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticByteMethodA;
  static constexpr auto new_array = &JNIEnv::NewByteArray;
  static constexpr auto get_array_elements = &JNIEnv::GetByteArrayElements;
  static constexpr auto release_array_elements = &JNIEnv::ReleaseByteArrayElements;
  static constexpr auto get_array_region = &JNIEnv::GetByteArrayRegion;
  static constexpr auto set_array_region = &JNIEnv::SetByteArrayRegion;
};

template <>
struct java__jni_t<char> {
  static constexpr auto call_method = &JNIEnv::CallCharMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticCharMethodA;
};

template <>
struct java__jni_t<char16_t> {
  using type = jchar;
  using array_type = jcharArray;

  static constexpr auto call_method = &JNIEnv::CallCharMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticCharMethodA;
  static constexpr auto new_array = &JNIEnv::NewCharArray;
  static constexpr auto get_array_elements = &JNIEnv::GetCharArrayElements;
  static constexpr auto release_array_elements = &JNIEnv::ReleaseCharArrayElements;
  static constexpr auto get_array_region = &JNIEnv::GetCharArrayRegion;
  static constexpr auto set_array_region = &JNIEnv::SetCharArrayRegion;
};

template <>
struct java__jni_t<short> {
  using type = jshort;
  using array_type = jshortArray;

  static constexpr auto call_method = &JNIEnv::CallShortMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticShortMethodA;
  static constexpr auto new_array = &JNIEnv::NewShortArray;
  static constexpr auto get_array_elements = &JNIEnv::GetShortArrayElements;
  static constexpr auto release_array_elements = &JNIEnv::ReleaseShortArrayElements;
  static constexpr auto get_array_region = &JNIEnv::GetShortArrayRegion;
  static constexpr auto set_array_region = &JNIEnv::SetShortArrayRegion;
};

template <>
struct java__jni_t<int> {
  using type = jint;
  using array_type = jintArray;

  static constexpr auto call_method = &JNIEnv::CallIntMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticIntMethodA;
  static constexpr auto new_array = &JNIEnv::NewIntArray;
  static constexpr auto get_array_elements = &JNIEnv::GetIntArrayElements;
  static constexpr auto release_array_elements = &JNIEnv::ReleaseIntArrayElements;
  static constexpr auto get_array_region = &JNIEnv::GetIntArrayRegion;
  static constexpr auto set_array_region = &JNIEnv::SetIntArrayRegion;
};

template <>
struct java__jni_t<long> {
  using type = jlong;
  using array_type = jlongArray;

  static constexpr auto call_method = &JNIEnv::CallLongMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticLongMethodA;
  static constexpr auto new_array = &JNIEnv::NewLongArray;
  static constexpr auto get_array_elements = &JNIEnv::GetLongArrayElements;
  static constexpr auto release_array_elements = &JNIEnv::ReleaseLongArrayElements;
  static constexpr auto get_array_region = &JNIEnv::GetLongArrayRegion;
  static constexpr auto set_array_region = &JNIEnv::SetLongArrayRegion;
};

template <>
struct java__jni_t<long long> {
  static constexpr auto call_method = &JNIEnv::CallLongMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticLongMethodA;
};

template <>
struct java__jni_t<float> {
  using type = jfloat;
  using array_type = jfloatArray;

  static constexpr auto call_method = &JNIEnv::CallFloatMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticFloatMethodA;
  static constexpr auto new_array = &JNIEnv::NewFloatArray;
  static constexpr auto get_array_elements = &JNIEnv::GetFloatArrayElements;
  static constexpr auto release_array_elements = &JNIEnv::ReleaseFloatArrayElements;
  static constexpr auto get_array_region = &JNIEnv::GetFloatArrayRegion;
  static constexpr auto set_array_region = &JNIEnv::SetFloatArrayRegion;
};

template <>
struct java__jni_t<double> {
  using type = jdouble;
  using array_type = jdoubleArray;

  static constexpr auto call_method = &JNIEnv::CallDoubleMethodA;
  static constexpr auto call_static_method = &JNIEnv::CallStaticDoubleMethodA;
  static constexpr auto new_array = &JNIEnv::NewDoubleArray;
  static constexpr auto get_array_elements = &JNIEnv::GetDoubleArrayElements;
  static constexpr auto release_array_elements = &JNIEnv::ReleaseDoubleArrayElements;
  static constexpr auto get_array_region = &JNIEnv::GetDoubleArrayRegion;
  static constexpr auto set_array_region = &JNIEnv::SetDoubleArrayRegion;
};

template <typename T>
concept java__primitive_array_element = requires {
  typename java__jni_t<T>::array_type;
};

template <typename T>
struct java_array_t;

template <java__primitive_array_element T>
struct java_array_t<T> : java_object_t<"java/lang/Object"> {
  using jni = java__jni_t<T>;

  static constexpr size_t npos = -1;

  java_array_t() : java_object_t(), elements_(nullptr) {}

  java_array_t(JNIEnv *env, jobject handle) : java_object_t(env, handle), elements_(nullptr) {}

  java_array_t(JNIEnv *env, int len) : java_array_t(env, java_check_exception(env, (env->*jni::new_array)(len))) {}

  java_array_t(java_array_t &&that) : java_array_t() {
    swap(that);
  }

  java_array_t(const java_array_t &that) : java_object_t(that), elements_(nullptr) {}

  ~java_array_t() {
    if (elements_) release_elements(0);
  }

  java_array_t &
  operator=(java_array_t that) {
    swap(that);

    return *this;
  }

  operator typename jni::array_type() const {
    return array();
  }

  operator T *() const {
    if (elements_ == nullptr) elements_ = java_check_exception(env_, (env_->*jni::get_array_elements)(array(), nullptr));

    return reinterpret_cast<T *>(elements_);
  }

  T &operator[](ptrdiff_t idx) {
    return static_cast<T *>(*this)[idx];
  }

  const T &operator[](ptrdiff_t idx) const {
    return static_cast<T *>(*this)[idx];
  }

  void
  swap(java_array_t &that) {
    java_object_t::swap(that);

    java__swap(elements_, that.elements_);
  }

  auto
  size() const {
    return env_->GetArrayLength(array());
  }

  void
  commit() const {
    if (elements_) release_elements(JNI_COMMIT);
  }

  void
  abort() const {
    if (elements_ == nullptr) return;

    release_elements(JNI_ABORT);

    elements_ = nullptr;
  }

  void
  copy_to(T *dest, size_t len, size_t start = 0) const {
    (env_->*jni::get_array_region)(array(), start, len, reinterpret_cast<typename jni::type *>(dest));

    java_check_exception(env_);
  }

  template <java__span_of<T> S>
  void
  copy_to(S &&dest, size_t start = 0) const {
    copy_to(dest.data(), dest.size(), start);
  }

  void
  copy_from(const T *src, size_t len, size_t start = 0) {
    (env_->*jni::set_array_region)(array(), start, len, reinterpret_cast<const typename jni::type *>(src));

    java_check_exception(env_);
  }

  template <java__span_of<const T> S>
  void
  copy_from(S &&src, size_t start = 0) {
    copy_from(src.data(), src.size(), start);
  }

  template <typename S = java__std_t<>>
  auto
  slice(size_t start = 0, size_t count = npos) const {
    return S::slice(*this, start, count);
  }

private:
  typename jni::array_type
  array() const {
    return reinterpret_cast<typename jni::array_type>(handle_);
  }

  void
  release_elements(jint mode) const {
    (env_->*jni::release_array_elements)(array(), elements_, mode);
  }

  mutable typename jni::type *elements_;
};

template <typename T>
static auto
java_marshall_value(JNIEnv *env, T value);

template <typename T>
struct java_type_info_t;

template <typename T>
static auto
java_unmarshall_value(JNIEnv *env, typename java_type_info_t<T>::type value);

template <typename T>
struct java_array_t : java_object_t<"java/lang/Object"> {
  static_assert(java_is_same<typename java_type_info_t<T>::type, jobject>, "Arrays of primitive type T are not supported");

  java_array_t() : java_object_t() {}

  java_array_t(JNIEnv *env, jobjectArray handle) : java_object_t(env, handle) {}

  java_array_t(JNIEnv *env, int len, jclass type, jobject initial)
      : java_array_t(env, java_check_exception(env, env->NewObjectArray(len, type, initial))) {}

  java_array_t(JNIEnv *env, int len, jclass type)
      : java_array_t(env, len, type, nullptr) {}

  java_array_t(java_array_t &&that) {
    swap(that);
  }

  java_array_t(const java_array_t &that) : java_object_t(that) {}

  java_array_t &
  operator=(java_array_t that) {
    swap(that);

    return *this;
  }

  operator jobjectArray() const {
    return reinterpret_cast<jobjectArray>(handle_);
  }

  auto
  size() const {
    return env_->GetArrayLength(jarray(handle_));
  }

  auto
  get(int i) const {
    return java_unmarshall_value<T>(env_, java_check_exception(env_, env_->GetObjectArrayElement(*this, i)));
  }

  void
  set(int i, T value) const {
    auto marshalled = java_marshall_value(env_, java__move(value));

    if (java_check_exception(env_)) return;

    env_->SetObjectArrayElement(*this, i, marshalled);

    java_check_exception(env_);
  }
};

struct java_byte_buffer_t : java_object_t<"java/nio/ByteBuffer"> {
  java_byte_buffer_t() : java_object_t(), data_(nullptr), size_(0) {}

  java_byte_buffer_t(JNIEnv *env, jobject handle)
      : java_object_t(env, handle),
        data_(env->GetDirectBufferAddress(handle)),
        size_(env->GetDirectBufferCapacity(handle)) {}

  java_byte_buffer_t(JNIEnv *env, uint8_t *data, size_t len)
      : java_byte_buffer_t(env, java_check_exception(env, env->NewDirectByteBuffer(data, len))) {}

  java_byte_buffer_t(java_byte_buffer_t &&that) : java_byte_buffer_t() {
    swap(that);
  }

  java_byte_buffer_t(const java_byte_buffer_t &that) : java_object_t(that), data_(that.data_), size_(that.size_) {}

  java_byte_buffer_t &
  operator=(java_byte_buffer_t that) {
    swap(that);

    return *this;
  }

  operator jobjectArray() const {
    return reinterpret_cast<jobjectArray>(handle_);
  }

  uint8_t &
  operator[](ptrdiff_t i) {
    return reinterpret_cast<uint8_t *>(data_)[i];
  }

  const uint8_t
  operator[](ptrdiff_t i) const {
    return reinterpret_cast<uint8_t *>(data_)[i];
  }

  void
  swap(java_byte_buffer_t &that) {
    java_object_t::swap(that);

    java__swap(data_, that.data_);
    java__swap(size_, that.size_);
  }

  auto
  data() const {
    return reinterpret_cast<uint8_t *>(data_);
  }

  auto
  size() const {
    return size_;
  }

  auto
  empty() const {
    return size_ == 0;
  }

  auto
  begin() const {
    return reinterpret_cast<uint8_t *>(data_);
  }

  auto
  end() const {
    return reinterpret_cast<uint8_t *>(data_) + size_;
  }

private:
  void *data_;
  size_t size_;
};

template <>
struct java_type_info_t<void> {
  using type = void;

  static constexpr java_string_literal_t signature = "V";
};

template <>
struct java_type_info_t<bool> {
  using type = jboolean;

  static constexpr java_string_literal_t signature = "Z";

  static auto
  marshall(JNIEnv *env, bool value) {
    return static_cast<jboolean>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jboolean value) {
    return static_cast<bool>(value);
  }
};

template <>
struct java_type_info_t<unsigned char> {
  using type = jbyte;

  static constexpr java_string_literal_t signature = "B";

  static auto
  marshall(JNIEnv *env, unsigned char value) {
    return static_cast<jbyte>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jbyte value) {
    return static_cast<unsigned char>(value);
  }
};

template <>
struct java_type_info_t<char> {
  using type = jchar;

  static constexpr java_string_literal_t signature = "C";

  static auto
  marshall(JNIEnv *env, char value) {
    return static_cast<jchar>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jchar value) {
    return static_cast<char>(value);
  }
};

template <>
struct java_type_info_t<char16_t> {
  using type = jchar;

  static constexpr java_string_literal_t signature = "C";

  static auto
  marshall(JNIEnv *env, char16_t value) {
    return static_cast<jchar>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jchar value) {
    return static_cast<char16_t>(value);
  }
};

template <>
struct java_type_info_t<short> {
  using type = jshort;

  static constexpr java_string_literal_t signature = "S";

  static auto
  marshall(JNIEnv *env, short value) {
    return static_cast<jshort>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jshort value) {
    return static_cast<short>(value);
  }
};

template <>
struct java_type_info_t<int> {
  using type = jint;

  static constexpr java_string_literal_t signature = "I";

  static auto
  marshall(JNIEnv *env, int value) {
    return static_cast<jint>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jint value) {
    return static_cast<int>(value);
  }
};

template <>
struct java_type_info_t<long> {
  using type = jlong;

  static constexpr java_string_literal_t signature = "J";

  static auto
  marshall(JNIEnv *env, long value) {
    return static_cast<jlong>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jlong value) {
    return static_cast<long>(value);
  }
};

template <>
struct java_type_info_t<long long> {
  using type = jlong;

  static constexpr java_string_literal_t signature = "J";

  static auto
  marshall(JNIEnv *env, long long value) {
    return static_cast<jlong>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jlong value) {
    return static_cast<long long>(value);
  }
};

template <>
struct java_type_info_t<unsigned long> {
  using type = jlong;

  static constexpr java_string_literal_t signature = "J";

  static auto
  marshall(JNIEnv *env, unsigned long value) {
    return static_cast<jlong>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jlong value) {
    return static_cast<unsigned long>(value);
  }
};

template <>
struct java_type_info_t<unsigned long long> {
  using type = jlong;

  static constexpr java_string_literal_t signature = "J";

  static auto
  marshall(JNIEnv *env, unsigned long long value) {
    return static_cast<jlong>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jlong value) {
    return static_cast<unsigned long long>(value);
  }
};

template <>
struct java_type_info_t<float> {
  using type = jfloat;

  static constexpr java_string_literal_t signature = "F";

  static auto
  marshall(JNIEnv *env, float value) {
    return static_cast<jfloat>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jfloat value) {
    return static_cast<float>(value);
  }
};

template <>
struct java_type_info_t<double> {
  using type = jdouble;

  static constexpr java_string_literal_t signature = "D";

  static auto
  marshall(JNIEnv *env, double value) {
    return static_cast<jdouble>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jdouble value) {
    return static_cast<double>(value);
  }
};

template <java_class_name_t N>
struct java_type_info_t<java_object_t<N>> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "L" + N + ";";

  static auto
  marshall(JNIEnv *env, const java_object_t<N> &value) {
    return static_cast<jobject>(value);
  }

  static auto
  unmarshall(JNIEnv *env, const jobject &value) {
    return java_object_t<N>(env, value);
  }
};

template <>
struct java_type_info_t<java_string_t> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "Ljava/lang/String;";

  static auto
  marshall(JNIEnv *env, const java_string_t &value) {
    return static_cast<jobject>(value);
  }

  static auto
  unmarshall(JNIEnv *env, const jobject &value) {
    return java_string_t(env, value);
  }
};

template <java_class_name_t N, typename T>
struct java_type_info_t<java_class_t<N, T>> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "Ljava/lang/Class;";

  static auto
  marshall(JNIEnv *env, const java_class_t<N, T> &value) {
    return static_cast<jobject>(value);
  }

  static auto
  unmarshall(JNIEnv *env, const jobject &value) {
    return java_class_t<N, T>(env, value);
  }
};

template <typename R>
struct java_type_info_t<R(void)> {
  static constexpr java_string_literal_t signature = "()" + java_type_info_t<R>::signature;
};

template <typename R, typename... A>
struct java_type_info_t<R(A...)> {
  static constexpr java_string_literal_t signature = "(" + (java_string_literal_t("") + ... + java_type_info_t<A>::signature) + ")" + java_type_info_t<R>::signature;
};

template <>
struct java_type_info_t<java_byte_buffer_t> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "Ljava/nio/ByteBuffer;";

  static auto
  marshall(JNIEnv *env, const java_byte_buffer_t &value) {
    return static_cast<jobject>(value);
  }

  static auto
  unmarshall(JNIEnv *env, const jobject &value) {
    return java_byte_buffer_t(env, value);
  }
};

template <typename T>
struct java_type_info_t<java_array_t<T>> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "[" + java_type_info_t<T>::signature;

  static auto
  marshall(JNIEnv *env, const java_array_t<T> &value) {
    return static_cast<jobject>(value);
  }

  static auto
  unmarshall(JNIEnv *env, jobject value) {
    return java_array_t<T>(env, value);
  }
};

template <>
struct java_type_info_t<const char *> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "Ljava/lang/String;";

  static auto
  marshall(JNIEnv *env, const char *value) {
    return java_check_exception(env, env->NewStringUTF(value));
  }
};

template <typename T>
static auto
java_marshall_value(JNIEnv *env, T value) {
  return java_type_info_t<T>::marshall(env, value);
}

template <typename T>
static jvalue
java_marshall_argument_value(JNIEnv *env, T value) {
  auto marshalled = java_marshall_value(env, value);

  using type = decltype(marshalled);

  jvalue result{};

  if constexpr (java_is_same<type, jboolean>) result.z = marshalled;
  else if constexpr (java_is_same<type, jbyte>) result.b = marshalled;
  else if constexpr (java_is_same<type, jchar>) result.c = marshalled;
  else if constexpr (java_is_same<type, jshort>) result.s = marshalled;
  else if constexpr (java_is_same<type, jint>) result.i = marshalled;
  else if constexpr (java_is_same<type, jlong>) result.j = marshalled;
  else if constexpr (java_is_same<type, jfloat>) result.f = marshalled;
  else if constexpr (java_is_same<type, jdouble>) result.d = marshalled;
  else result.l = reinterpret_cast<jobject>(marshalled);

  return result;
}

template <typename T>
static auto
java_unmarshall_value(JNIEnv *env, typename java_type_info_t<T>::type value) {
  return java_type_info_t<T>::unmarshall(env, value);
}

struct java_env_t {
  java_env_t() : vm_(nullptr), env_(nullptr), detach_(false) {}

  java_env_t(JavaVM *vm, JNIEnv *env, bool detach) : vm_(vm), env_(env), detach_(detach) {}

  java_env_t(JNIEnv *env) : vm_(nullptr), env_(env), detach_(false) {
    env_->GetJavaVM(&vm_);
  }

  java_env_t(java_env_t &&that) : java_env_t() {
    swap(that);
  }

  java_env_t(const java_env_t &) = delete;

  ~java_env_t() {
    if (detach_) vm_->DetachCurrentThread();
  }

  java_env_t &
  operator=(java_env_t &&that) {
    swap(that);

    return *this;
  }

  java_env_t &
  operator=(const java_env_t &) = delete;

  operator JNIEnv *() const {
    return env_;
  }

  void
  swap(java_env_t &that) {
    java__swap(vm_, that.vm_);
    java__swap(env_, that.env_);
    java__swap(detach_, that.detach_);
  }

private:
  JavaVM *vm_;
  JNIEnv *env_;
  bool detach_;
};

struct java_vm_t {
  java_vm_t() : vm_(nullptr), destroy_(false) {}

  java_vm_t(JavaVM *vm, bool destroy) : vm_(vm), destroy_(destroy) {}

  java_vm_t(JavaVM *vm) : vm_(vm), destroy_(false) {}

  java_vm_t(java_vm_t &&that) : java_vm_t() {
    swap(that);
  }

  java_vm_t(const java_vm_t &) = delete;

  ~java_vm_t() {
    if (destroy_) vm_->DestroyJavaVM();
  }

  java_vm_t &
  operator=(java_vm_t &&that) {
    swap(that);

    return *this;
  }

  java_vm_t &
  operator=(const java_vm_t &) = delete;

  operator JavaVM *() const {
    return vm_;
  }

  void
  swap(java_vm_t &that) {
    java__swap(vm_, that.vm_);
    java__swap(destroy_, that.destroy_);
  }

  static int
  get_created(java_vm_t &result) {
    int err;

    JavaVM *vm;
    jsize len;
    err = JNI_GetCreatedJavaVMs(&vm, 1, &len);
    if (err != JNI_OK) return err;

    if (len == 0) return JNI_ERR;

    result = java_vm_t(vm, false);

    return JNI_OK;
  }

  template <typename S = java__std_t<>>
  static auto
  get_created() {
    return S::get_created();
  }

  static int
  create(java_vm_t &vm, java_env_t &env, JavaVMOption *options = nullptr, size_t len = 0) {
    int err;

    JavaVMInitArgs args;

    args.version = JNI_VERSION_1_6;
    args.options = options;
    args.nOptions = static_cast<jint>(len);
    args.ignoreUnrecognized = true;

    JavaVM *vm_handle;
    JNIEnv *env_handle;

#if defined(__ANDROID__)
    err = JNI_CreateJavaVM(&vm_handle, &env_handle, &args);
#else
    err = JNI_CreateJavaVM(&vm_handle, reinterpret_cast<void **>(&env_handle), reinterpret_cast<void *>(&args));
#endif

    if (err != JNI_OK) return err;

    vm = java_vm_t(vm_handle, true);
    env = java_env_t(vm_handle, env_handle, false);

    return JNI_OK;
  }

  template <typename S = java__std_t<>>
  static auto
  create(const typename S::options_t &options) {
    return S::create(options);
  }

  template <typename S = java__std_t<>>
  static auto
  create() {
    return S::create({});
  }

  int
  get_env(java_env_t &result) const {
    int err;

    JNIEnv *env;
    err = vm_->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6);
    if (err != JNI_OK) return err;

    result = java_env_t(vm_, env, false);

    return JNI_OK;
  }

  template <typename S = java__std_t<>>
  auto
  get_env() const {
    return S::get_env(*this);
  }

  java_env_t
  attach_current_thread() const {
    int err;

    JNIEnv *env;

#if defined(__ANDROID__)
    err = vm_->AttachCurrentThread(&env, nullptr);
#else
    err = vm_->AttachCurrentThread(reinterpret_cast<void **>(&env), nullptr);
#endif

    if (err != JNI_OK) {
#if JAVA__EXCEPTIONS
      throw std::invalid_argument("Could not attach current thread");
#else
      return java_env_t();
#endif
    }

    return java_env_t(vm_, env, true);
  }

private:
  JavaVM *vm_;
  bool destroy_;
};

template <auto fn>
struct java_callback_t;

template <typename T, typename R, typename... A, R fn(java_env_t, T, A...)>
struct java_callback_t<fn> {
  using result_t = typename java_type_info_t<R>::type;

  static constexpr java_string_literal_t signature = "(" + (java_string_literal_t("") + ... + java_type_info_t<A>::signature) + ")" + java_type_info_t<R>::signature;

  static constexpr auto
  create() {
    return +[](JNIEnv *env, typename java_type_info_t<T>::type receiver, typename java_type_info_t<A>::type... args) noexcept -> result_t {
      return java__try(env, [&] {
        return call(env, java_unmarshall_value<T>(env, receiver), java_unmarshall_value<A>(env, args)...);
      });
    };
  }

private:
  static result_t
  call(JNIEnv *env, T receiver, A... args) {
    if constexpr (!JAVA__EXCEPTIONS) {
      if (env->ExceptionCheck()) return result_t();
    }

    if constexpr (java_is_same<R, void>) {
      fn(java_env_t(env), java__move(receiver), java__move(args)...);
    } else {
      return java_marshall_value<R>(env, fn(java_env_t(env), java__move(receiver), java__move(args)...));
    }
  }
};

template <auto fn>
struct java_type_info_t<java_callback_t<fn>> {
  static constexpr java_string_literal_t signature = java_callback_t<fn>::signature;
};

template <typename T>
struct java_field_accessor_t;

template <>
struct java_field_accessor_t<bool> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetBooleanField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticBooleanField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jboolean value) {
    env->SetBooleanField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jboolean value) {
    env->SetStaticBooleanField(receiver, field, value);
  }
};

template <>
struct java_field_accessor_t<unsigned char> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetByteField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticByteField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jbyte value) {
    env->SetByteField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jbyte value) {
    env->SetStaticByteField(receiver, field, value);
  }
};

template <>
struct java_field_accessor_t<char> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetCharField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticCharField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jchar value) {
    env->SetCharField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jchar value) {
    env->SetStaticCharField(receiver, field, value);
  }
};

template <>
struct java_field_accessor_t<char16_t> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetCharField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticCharField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jchar value) {
    env->SetCharField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jchar value) {
    env->SetStaticCharField(receiver, field, value);
  }
};

template <>
struct java_field_accessor_t<short> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetShortField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticShortField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jshort value) {
    env->SetShortField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jshort value) {
    env->SetStaticShortField(receiver, field, value);
  }
};

template <>
struct java_field_accessor_t<int> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetIntField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticIntField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jint value) {
    env->SetIntField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jint value) {
    env->SetStaticIntField(receiver, field, value);
  }
};

template <>
struct java_field_accessor_t<long> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetLongField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticLongField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jlong value) {
    env->SetLongField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jlong value) {
    env->SetStaticLongField(receiver, field, value);
  }
};

template <>
struct java_field_accessor_t<long long> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetLongField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticLongField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jlong value) {
    env->SetLongField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jlong value) {
    env->SetStaticLongField(receiver, field, value);
  }
};

template <>
struct java_field_accessor_t<float> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetFloatField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticFloatField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jfloat value) {
    env->SetFloatField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jfloat value) {
    env->SetStaticFloatField(receiver, field, value);
  }
};

template <>
struct java_field_accessor_t<double> {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return env->GetDoubleField(receiver, field);
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return env->GetStaticDoubleField(receiver, field);
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, jdouble value) {
    env->SetDoubleField(receiver, field, value);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, jdouble value) {
    env->SetStaticDoubleField(receiver, field, value);
  }
};

template <typename T>
struct java_field_accessor_t {
  static auto
  get(JNIEnv *env, jobject receiver, jfieldID field) {
    return java_unmarshall_value<T>(env, env->GetObjectField(receiver, field));
  }

  static auto
  get(JNIEnv *env, jclass receiver, jfieldID field) {
    return java_unmarshall_value<T>(env, env->GetStaticObjectField(receiver, field));
  }

  static void
  set(JNIEnv *env, jobject receiver, jfieldID field, T value) {
    auto marshalled = java_marshall_value(env, java__move(value));

    if (java_check_exception(env)) return;

    env->SetObjectField(receiver, field, marshalled);
  }

  static void
  set(JNIEnv *env, jclass receiver, jfieldID field, T value) {
    auto marshalled = java_marshall_value(env, java__move(value));

    if (java_check_exception(env)) return;

    env->SetStaticObjectField(receiver, field, marshalled);
  }
};

struct java_field_base_t {
  java_field_base_t() : env_(nullptr), class_(nullptr), id_(nullptr) {}

  java_field_base_t(JNIEnv *env, jclass clazz, jfieldID id) : env_(env), class_(clazz), id_(id) {}

  java_field_base_t(java_field_base_t &&) = default;

  java_field_base_t(const java_field_base_t &) = delete;

  java_field_base_t &
  operator=(java_field_base_t &&) = default;

  java_field_base_t &
  operator=(const java_field_base_t &) = delete;

  operator jfieldID() const {
    return id_;
  }

protected:
  JNIEnv *env_;
  jclass class_;
  jfieldID id_;
};

template <java_class_name_t N, typename T>
struct java_field_t : java_field_base_t {
  auto
  get(const java_object_t<N> &receiver) const {
    return java_field_accessor_t<T>::get(env_, receiver, id_);
  }

  void
  set(const java_object_t<N> &receiver, T value) const {
    java_field_accessor_t<T>::set(env_, receiver, id_, value);
  }
};

template <java_class_name_t N, typename T>
struct java_static_field_t : java_field_base_t {
  auto
  get() const {
    return java_field_accessor_t<T>::get(env_, class_, id_);
  }

  void
  set(T value) const {
    java_field_accessor_t<T>::set(env_, class_, id_, value);
  }
};

template <java_class_name_t N>
template <typename T>
T
java_object_t<N>::get(const java_field_t<N, T> &field) const {
  return field.get(*this);
}

template <java_class_name_t N>
template <typename T>
void
java_object_t<N>::set(const java_field_t<N, T> &field, T value) const {
  return field.set(*this, value);
}

template <typename T>
struct java_method_invoker_t;

template <typename R, typename... A>
struct java_method_invoker_t<R(A...)> {
  static R
  call(JNIEnv *env, jobject receiver, jmethodID method, A... args) {
    return invoke(env, java__jni_t<R>::call_method, receiver, method, java__move(args)...);
  }

  static R
  call(JNIEnv *env, jclass receiver, jmethodID method, A... args) {
    return invoke(env, java__jni_t<R>::call_static_method, receiver, method, java__move(args)...);
  }

private:
  template <typename F, typename H>
  static R
  invoke(JNIEnv *env, F fn, H receiver, jmethodID method, A... args) {
    if (method == nullptr) return R();

    jvalue argv[] = {
      java_marshall_argument_value(env, java__move(args))...
    };

    if constexpr (sizeof...(A) > 0) {
      if (java_check_exception(env)) return R();
    }

    if constexpr (java_is_same<R, void>) {
      (env->*fn)(receiver, method, argv);

      java_check_exception(env);
    } else {
      auto result = (env->*fn)(receiver, method, argv);

      if (java_check_exception(env)) return R();

      return java_unmarshall_value<R>(env, result);
    }
  }
};

struct java_method_base_t {
  java_method_base_t() : env_(nullptr), class_(nullptr), id_(nullptr) {}

  java_method_base_t(JNIEnv *env, jclass clazz, jmethodID id) : env_(env), class_(clazz), id_(id) {}

  java_method_base_t(java_method_base_t &&) = default;

  java_method_base_t(const java_method_base_t &) = delete;

  java_method_base_t &
  operator=(java_method_base_t &&) = default;

  java_method_base_t &
  operator=(const java_method_base_t &) = delete;

  operator jmethodID() const {
    return id_;
  }

protected:
  JNIEnv *env_;
  jclass class_;
  jmethodID id_;
};

template <java_class_name_t, typename>
struct java_method_t;

template <java_class_name_t N, typename R, typename... A>
struct java_method_t<N, R(A...)> : java_method_base_t {
  R call(const java_object_t<N> &receiver, A... args) const {
    return java_method_invoker_t<R(A...)>::call(env_, receiver, id_, java__move(args)...);
  }

  R operator()(const java_object_t<N> &receiver, A... args) const {
    return call(receiver, java__move(args)...);
  }
};

template <java_class_name_t N>
template <typename... A>
void
java_object_t<N>::apply(const java_method_t<N, void(A...)> &method, A... args) const {
  method(*this, java__move(args)...);
}

template <java_class_name_t N>
template <typename R, typename... A>
R
java_object_t<N>::apply(const java_method_t<N, R(A...)> &method, A... args) const {
  return method(*this, java__move(args)...);
}

template <typename T>
struct java_static_method_t;

template <typename R, typename... A>
struct java_static_method_t<R(A...)> : java_method_base_t {
  R call(A... args) const {
    return java_method_invoker_t<R(A...)>::call(env_, class_, id_, java__move(args)...);
  }

  R operator()(A... args) const {
    return call(java__move(args)...);
  }
};

template <auto fn>
struct java_native_method_t {
  java_native_method_t(const char *name) : name_(name) {}

  java_native_method_t(java_native_method_t &&) = default;

  java_native_method_t(const java_native_method_t &) = delete;

  java_native_method_t &
  operator=(java_native_method_t &&) = default;

  java_native_method_t &
  operator=(const java_native_method_t &) = delete;

private:
  operator JNINativeMethod() const {
    return {
      .name = const_cast<char *>(name_),
      .signature = const_cast<char *>(java_callback_t<fn>::signature.c_str()),
      .fnPtr = reinterpret_cast<void *>(java_callback_t<fn>::create()),
    };
  }

  template <java_class_name_t, typename>
  friend struct java_class_t;

private:
  const char *name_;
};

template <typename T>
constexpr bool java_is_native_method = false;

template <auto fn>
constexpr bool java_is_native_method<java_native_method_t<fn>> = true;

template <typename T>
concept java_native_method = java_is_native_method<T>;

template <java_class_name_t N, typename T = java_object_t<N>>
struct java_class_t : java_object_t<"java/lang/Class"> {
  java_class_t() : java_object_t() {}

  java_class_t(JNIEnv *env, jobject clazz) : java_object_t(env, clazz) {}

  java_class_t(JNIEnv *env) : java_object_t(env, nullptr) {
    handle_ = java_check_exception(env_, env_->FindClass(N));
  }

  java_class_t(java_class_t &&that) {
    swap(that);
  }

  java_class_t(const java_class_t &that) : java_object_t(that) {}

  java_class_t &
  operator=(java_class_t that) {
    swap(that);

    return *this;
  }

  operator jclass() const {
    return reinterpret_cast<jclass>(handle_);
  }

  template <typename... A>
  T operator()(A... args) const {
    auto init = get_method<void(A...)>("<init>");

    if (static_cast<jmethodID>(init) == nullptr) return T();

    jvalue argv[] = {
      java_marshall_argument_value(env_, java__move(args))...
    };

    if constexpr (sizeof...(A) > 0) {
      if (java_check_exception(env_)) return T();
    }

    auto result = env_->NewObjectA(jclass(handle_), init, argv);

    if (java_check_exception(env_)) return T();

    return T(env_, result);
  }

  template <typename U>
  auto
  get_field(const char *name) const {
    auto signature = java_type_info_t<U>::signature.c_str();

    auto id = env_->GetFieldID(jclass(handle_), name, signature);

    java_check_exception(env_);

    return java_field_t<N, U>(java_field_base_t(env_, jclass(handle_), id));
  }

  template <typename U, java__c_string S>
  auto
  get_field(const S &name) const {
    return get_field<U>(name.c_str());
  }

  template <typename U>
  auto
  get_static_field(const char *name) const {
    auto signature = java_type_info_t<U>::signature.c_str();

    auto id = env_->GetStaticFieldID(jclass(handle_), name, signature);

    java_check_exception(env_);

    return java_static_field_t<N, U>(java_field_base_t(env_, jclass(handle_), id));
  }

  template <typename U, java__c_string S>
  auto
  get_static_field(const S &name) const {
    return get_static_field<U>(name.c_str());
  }

  template <typename U>
  auto
  get_method(const char *name) const {
    auto signature = java_type_info_t<U>::signature.c_str();

    auto id = env_->GetMethodID(jclass(handle_), name, signature);

    java_check_exception(env_);

    return java_method_t<N, U>(java_method_base_t(env_, jclass(handle_), id));
  }

  template <typename U, java__c_string S>
  auto
  get_method(const S &name) const {
    return get_method<U>(name.c_str());
  }

  template <typename U>
  auto
  get_static_method(const char *name) const {
    auto signature = java_type_info_t<U>::signature.c_str();

    auto id = env_->GetStaticMethodID(jclass(handle_), name, signature);

    java_check_exception(env_);

    return java_static_method_t<U>(java_method_base_t(env_, jclass(handle_), id));
  }

  template <typename U, java__c_string S>
  auto
  get_static_method(const S &name) const {
    return get_static_method<U>(name.c_str());
  }

  template <typename U>
  U
  get(const java_static_field_t<N, U> &field) const {
    return java_field_accessor_t<U>::get(env_, jclass(handle_), field);
  }

  template <typename U>
  void
  set(const java_static_field_t<N, U> &field, const U &value) const {
    java_field_accessor_t<U>::set(env_, jclass(handle_), field, value);
  }

  template <typename... A>
  void
  apply(const java_static_method_t<void(A...)> &method, A... args) const {
    method(java__move(args)...);
  }

  template <typename R, typename... A>
  R
  apply(const java_static_method_t<R(A...)> &method, A... args) const {
    return method(java__move(args)...);
  }

  template <java_native_method... M>
  void
  register_natives(M... methods) {
    env_->RegisterNatives(jclass(handle_), (JNINativeMethod[]) {methods...}, sizeof...(M));

    java_check_exception(env_);
  }

  void
  unregister_natives() {
    env_->UnregisterNatives(jclass(handle_));
  }
};

struct java_class_loader_t : java_object_t<"java/lang/ClassLoader"> {
  java_class_loader_t() : java_object_t() {}

  java_class_loader_t(JNIEnv *env, jobject handle) : java_object_t(env, handle) {}

  java_class_loader_t(java_class_loader_t &&that) {
    swap(that);
  }

  java_class_loader_t(const java_class_loader_t &that) : java_object_t(that) {}

  java_class_loader_t &
  operator=(java_class_loader_t that) {
    swap(that);

    return *this;
  }

  template <java_class_name_t N, typename T = java_object_t<N>>
  auto
  load_class(const char *class_name) {
    auto load_class = get_class().get_method<java_class_t<N, T>(const char *)>("loadClass");

    return java_class_t<N, T>(env_, load_class(*this, class_name));
  }

  template <java_class_name_t N, typename T = java_object_t<N>, java__c_string S>
  auto
  load_class(const S &class_name) {
    return load_class<N, T>(class_name.c_str());
  }

  template <java_class_name_t N, typename T = java_object_t<N>>
  auto
  load_class() {
    constexpr auto class_name = java__binary_name(N);

    return load_class<N, T>(class_name.c_str());
  }
};

struct java_thread_t : java_object_t<"java/lang/Thread"> {
  java_thread_t() : java_object_t() {}

  java_thread_t(JNIEnv *env, jobject handle) : java_object_t(env, handle) {}

  java_thread_t(java_thread_t &&that) {
    swap(that);
  }

  java_thread_t(const java_thread_t &that) : java_object_t(that) {}

  java_thread_t &
  operator=(java_thread_t that) {
    swap(that);

    return *this;
  }

  auto
  get_context_class_loader() {
    auto get_context_class_loader = get_class().get_method<java_object_t<"java/lang/ClassLoader">()>("getContextClassLoader");

    return java_class_loader_t(env_, get_context_class_loader(*this));
  }

  static auto
  current_thread(JNIEnv *env) {
    auto current_thread = get_class(env).get_static_method<java_object_t<"java/lang/Thread">()>("currentThread");

    return java_thread_t(env, current_thread());
  }
};
