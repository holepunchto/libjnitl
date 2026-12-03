# libjnitl

C++ template library for the Java Native Interface (JNI). It aims to make interacting with the low-level JNI API safer and more efficient by deriving type signatures, marshalling values, and managing references at compile time.

## Usage

`libjnitl` ships two headers:

- `<jnitl.h>` is the core of the library. It doesn't use the C++ standard library or need the C++ runtime, so it can be used in code that is compiled with `-fno-exceptions -fno-rtti` and linked without a C++ standard library, such as on Android with `ANDROID_STL=none`. When exceptions are enabled, Java exceptions are thrown as C++ exceptions, and native methods may throw C++ exceptions, which are rethrown as Java exceptions.
- `<jnitl/std.h>` includes `<jnitl.h>` and adds support for types from the C++ standard library, such as `std::string`, `std::vector`, and `std::optional`.

When exceptions are disabled, failures are reported the same way as the JNI API, by leaving a Java exception pending. Functions that fail return a default value, such as `0`, `false`, or an empty object, and calling a method or constructor whose lookup failed returns a default value without calling into Java. Native methods are not called if unmarshalling their arguments fails, and a Java exception that is pending when a native method returns is thrown in Java.

```cpp
auto parse_int = java_class_t<"java/lang/Integer">(env).get_static_method<int(const char *)>("parseInt");

int value = parse_int("not a number");

if (java_check_exception(env)) {
  // A `NumberFormatException` is pending.
}
```

## API

### VMs and environments

#### `java_vm_t`

A Java VM, wrapping a `JavaVM *`. It converts implicitly to `JavaVM *`. A `java_vm_t` that created its VM destroys it when it is itself destroyed. A `java_vm_t` can be moved, but not copied.

##### `static int java_vm_t::create(java_vm_t &vm, java_env_t &env, [JavaVMOption *options, size_t len])`

Create a VM and an environment for the current thread. Returns `JNI_OK` on success and a JNI error code otherwise.

```cpp
java_vm_t vm;
java_env_t env;
int err = java_vm_t::create(vm, env);
```

##### `static std::pair<java_vm_t, java_env_t> java_vm_t::create([std::vector<std::string> options])`

Like the above, but takes the options as strings and returns the VM and environment as a pair. Requires `<jnitl/std.h>`. Throws `std::invalid_argument` if the VM could not be created, or returns an empty pair when exceptions are disabled.

```cpp
auto [vm, env] = java_vm_t::create({"-Xcheck:jni"});
```

##### `static int java_vm_t::get_created(java_vm_t &result)`

Get the VM that has already been created in the current process, if any. Returns `JNI_OK` on success and `JNI_ERR` if no VM has been created.

##### `static std::optional<java_vm_t> java_vm_t::get_created()`

Like the above, but returns `std::nullopt` if no VM has been created. Requires `<jnitl/std.h>`.

##### `int java_vm_t.get_env(java_env_t &result)`

Get the environment of the current thread. Returns `JNI_OK` on success and `JNI_EDETACHED` if the current thread is not attached to the VM.

##### `std::optional<java_env_t> java_vm_t.get_env()`

Like the above, but returns `std::nullopt` if the current thread is not attached to the VM. Requires `<jnitl/std.h>`.

##### `java_env_t java_vm_t.attach_current_thread()`

Attach the current thread to the VM and return its environment, which detaches the thread when destroyed. Throws `std::invalid_argument` if the thread could not be attached, or returns an empty environment when exceptions are disabled.

#### `java_env_t`

The environment of a thread, wrapping a `JNIEnv *`. It converts implicitly to `JNIEnv *`, so it can be passed wherever the library takes a `JNIEnv *`. A `java_env_t` can be moved, but not copied.

### Objects

#### `java_object_t<N>`

A Java object of the class `N`, where `N` is the binary name of the class with `/` as the separator, such as `"java/lang/Object"`. It converts implicitly to `jobject`, and the class name is used to derive the type signatures of fields and methods:

```cpp
using java_uuid_t = java_object_t<"java/util/UUID">;
```

A `java_object_t<N>` is a thin wrapper around a `jobject` and is as cheap to copy as the pointer itself. Like the `jobject` it wraps, it is only valid as long as its reference is. To control the lifetime of the reference, use one of the reference types below.

An object of one class can be converted explicitly to an object of another, such as to pass a `String` where a `CharSequence` is expected. The conversion is not checked, so the object must be an instance of the class it is converted to:

```cpp
auto text = java_object_t<"java/lang/CharSequence">(string);
```

##### `java_class_t<N, java_object_t<N>> java_object_t<N>.get_class()`

Get the class of the object.

##### `static java_class_t<N, java_object_t<N>> java_object_t<N>::get_class(JNIEnv *env)`

Look up the class `N`.

#### `java_local_ref_t<T>`, `java_global_ref_t<T>`, `java_weak_global_ref_t<T>`

A local, global, or weak global reference to an object of type `T`, such as a `java_object_t<N>`. The reference is created when the object is constructed or copied and deleted when it is destroyed:

```cpp
java_global_ref_t<java_uuid_t> uuid(env, object);
```

#### `java_string_t`

A `java.lang.String`. Create one from a `NULL`-terminated UTF-8 C string with `java_string_t(JNIEnv *, const char *)`, or from any string type with a `c_str()` method, such as `std::string`. The string converts to a `const char *` with its contents in modified UTF-8, which are released when the `java_string_t` is destroyed, and to any string type that can be constructed from a `const char *`:

```cpp
java_string_t string(env, "hello");

std::string copy = string;
```

#### `java_array_t<T>`

A Java array of elements of type `T`. For the primitive types `bool`, `unsigned char`, `char16_t`, `short`, `int`, `long`, `float`, and `double`, create one with `java_array_t<T>(JNIEnv *, int len)`. The elements can then be accessed directly, which may pin or copy them:

- `operator T *()` and `operator[]` access the elements. Changes are written back when the array is destroyed.
- `commit()` writes back the changes without releasing the elements.
- `abort()` releases the elements without writing back the changes.
- `size()` returns the number of elements.

The elements can also be copied in and out of the array, which doesn't pin them:

- `copy_to(T *dest, size_t len, [size_t start])` and `copy_to(dest, [size_t start])` copy elements from the array, where `dest` is any contiguous container with `data()` and `size()`, such as a `std::span<T>` or a `std::vector<T>`.
- `copy_from(const T *src, size_t len, [size_t start])` and `copy_from(src, [size_t start])` copy elements to the array.
- `slice([size_t start, [size_t count]])` copies elements from the array to a `std::vector<T>`. Requires `<jnitl/std.h>`.

For other types, create one with `java_array_t<T>(JNIEnv *, int len, jclass type, [jobject initial])` and access its elements with `get(int i)` and `set(int i, T value)`.

#### `java_byte_buffer_t`

A direct `java.nio.ByteBuffer`. Create one that wraps native memory with `java_byte_buffer_t(JNIEnv *, uint8_t *data, size_t len)`, and access the memory with `data()`, `size()`, `operator[]`, `begin()`, and `end()`.

#### `java_thread_t`

A `java.lang.Thread`. Get the current thread with `java_thread_t::current_thread(JNIEnv *)` and its context class loader with `get_context_class_loader()`.

#### `java_class_loader_t`

A `java.lang.ClassLoader`. Load a class with `load_class<N>()`, which is useful on threads attached from native code, where `FindClass()` only finds system classes.

### Classes

#### `java_class_t<N, T>`

The class `N`, whose instances are represented by `T`, which defaults to `java_object_t<N>`. Look up a class with `java_class_t<N>(JNIEnv *)`:

```cpp
auto uuid_class = java_class_t<"java/util/UUID">(env);
```

##### `T java_class_t<N, T>.operator()(A... args)`

Construct an instance of the class by calling the constructor that takes arguments of types `A...`.

##### `java_field_t<N, U> java_class_t<N, T>.get_field<U>(name)`

Look up the field `name` of type `U`. Get and set its value on an object with `get(object)` and `set(object, value)`.

##### `java_static_field_t<N, U> java_class_t<N, T>.get_static_field<U>(name)`

Look up the static field `name` of type `U`. Get and set its value with `get()` and `set(value)`.

##### `java_method_t<N, R(A...)> java_class_t<N, T>.get_method<R(A...)>(name)`

Look up the method `name` that takes arguments of types `A...` and returns a result of type `R`. Call it on an object with `method(object, args...)`, which marshalls the arguments and unmarshalls the result:

```cpp
auto to_string = uuid_class.get_method<java_string_t()>("toString");

auto string = to_string(uuid);
```

##### `java_static_method_t<R(A...)> java_class_t<N, T>.get_static_method<R(A...)>(name)`

Look up the static method `name` that takes arguments of types `A...` and returns a result of type `R`. Call it with `method(args...)`.

```cpp
auto random_uuid = uuid_class.get_static_method<java_uuid_t()>("randomUUID");

auto uuid = random_uuid();
```

The type signatures of fields and methods are derived from their types, so `get_method<java_string_t(int)>()` looks up a method with the signature `(I)Ljava/lang/String;`. The `name` of a field or method is either a `const char *` or any string type with a `c_str()` method.

### Native methods

A C++ function can be registered as the implementation of a `native` Java method as long as its result and each of its arguments support type marshalling. The result may also be `void`. The function takes a `java_env_t` as its first argument and the receiver as its second, which is the object for instance methods and the class for static methods:

```java
public class Hello {
  public native long hello(String argument);
}
```

```cpp
static long
hello(java_env_t env, java_object_t<"Hello"> receiver, java_string_t argument) {
  return strlen(argument);
}
```

The function is passed as a template argument, so the glue that converts between Java and native values is generated at compile time and needs no allocation or state at runtime.

#### `java_native_method_t<fn>(const char *name)`

The native method `name` implemented by the function `fn`. Register native methods on a class with `register_natives()`:

```cpp
java_class_t<"Hello">(env).register_natives(java_native_method_t<hello>("hello"));
```

#### Errors

A native method reports a failure the same way as the JNI API: it makes a Java exception pending, such as with `ThrowNew()`, and returns. The result it returns is then ignored.

When exceptions are enabled, a native method may also throw a C++ exception, which is rethrown in Java:

| C++ exception           | Java exception                                                 |
| ----------------------- | -------------------------------------------------------------- |
| `java_exception_t`      | The Java exception it holds                                    |
| `std::invalid_argument` | `IllegalArgumentException` with the message of `what()`        |
| `std::out_of_range`     | `IndexOutOfBoundsException` with the message of `what()`       |
| `std::bad_alloc`        | `OutOfMemoryError` with the message of `what()`                |
| `std::exception`        | `RuntimeException` with the message of `what()`                |
| Any other exception     | `RuntimeException` with the message "Unknown native exception" |

If the Java exception is later caught in native code, the original C++ exception is rethrown, so a C++ exception that passes through Java keeps its type.

### Exceptions

#### `bool java_check_exception(JNIEnv *env)`

Check for a pending Java exception. When exceptions are enabled, a pending exception is cleared and thrown as a `java_exception_t`, or as the original C++ exception if it was thrown by a native method, and the function returns `false` if no exception is pending. When exceptions are disabled, the exception is left pending and the function returns `true`.

#### `java_exception_t`

A Java exception thrown as a C++ exception. It holds a global reference to the Java exception, which may be released on any thread. Only available when exceptions are enabled.

The exception that is thrown also derives from a standard exception, chosen by the class of the Java exception, with the result of `toString()` as its message. A subclass is mapped as its superclass is, so a `NumberFormatException` is thrown as a `std::invalid_argument`:

| Java exception                                                                                                    | C++ exception           |
| ----------------------------------------------------------------------------------------------------------------- | ----------------------- |
| `IllegalArgumentException`, `NullPointerException`, `ClassCastException`, `NoSuchFieldError`, `NoSuchMethodError` | `std::invalid_argument` |
| `IndexOutOfBoundsException`                                                                                       | `std::out_of_range`     |
| Any other exception                                                                                               | `std::runtime_error`    |

```cpp
try {
  parse_int("not a number");
} catch (const java_exception_t &error) {
  if (error.is_instance_of<"java/lang/NumberFormatException">(env)) {
    // ...
  }
}
```

##### `java_local_ref_t<T> java_exception_t.get(JNIEnv *env)`

Get a local reference to the Java exception, where `T` defaults to `java_object_t<"java/lang/Throwable">`.

##### `bool java_exception_t.is_instance_of<N>(JNIEnv *env)`

Whether the Java exception is an instance of the class `N`.

##### `std::optional<std::string> java_exception_t.message(JNIEnv *env)`

The result of `getMessage()`, or `std::nullopt` if the Java exception has no message.

### Type marshalling

At the core of `libjnitl` is a type marshalling system responsible for converting between JNI types, such as `jint` and `jobject`, and native C/C++ types. Type marshalling is accessed through `java_type_info_t<T>`, which describes the type `T` and implements the methods that convert `T` to and from its JNI type.

#### `java_type_info_t<T>`

```cpp
template <>
struct java_type_info_t<struct point> {
  // ...
};
```

##### `java_type_info_t<T>::type`

The JNI type used to represent `T`, such as `jint` or `jobject`.

##### `java_type_info_t<T>::signature`

The type signature of `T` as a `constexpr` `java_string_literal_t`, such as `"I"` or `"Ljava/lang/String;"`.

##### `static type java_type_info_t<T>::marshall(JNIEnv *, T)`

Convert a value of type `T` to its JNI type. Omit it if values of type `T` can't be passed to Java.

##### `static T java_type_info_t<T>::unmarshall(JNIEnv *, type)`

Convert a value of the JNI type to the type `T`. Omit it if values of type `T` can't be received from Java.

```cpp
struct point {
  int x;
  int y;
};

template <>
struct java_type_info_t<struct point> {
  using type = jobject;

  static constexpr java_string_literal_t signature = "Landroid/graphics/Point;";

  static auto
  marshall(JNIEnv *env, struct point value) {
    return static_cast<jobject>(java_class_t<"android/graphics/Point">(env)(value.x, value.y));
  }

  static auto
  unmarshall(JNIEnv *env, jobject value) {
    java_object_t<"android/graphics/Point"> object(env, value);

    auto clazz = object.get_class();

    struct point result = {clazz.get_field<int>("x").get(object), clazz.get_field<int>("y").get(object)};

    return result;
  }
};
```

### Builtin types

`libjnitl` comes with a number of builtin `java_type_info_t<T>` implementations to cover the most common Java, C, and C++ types. To add support for your own types, see the [Type marshalling](#type-marshalling) section above.

#### `void`

The `void` type in Java. It is only valid as the result of methods.

#### `bool`

A `boolean` in Java.

#### `unsigned char`

A `byte` in Java.

#### `char`

A `char` in Java.

> [!NOTE]
> A `char` in Java is a 16-bit UTF-16 code unit, so values outside the range of a C++ `char` are truncated. Use `char16_t` to keep the full range.

#### `char16_t`

A `char` in Java.

#### `short`

A `short` in Java.

#### `int`

An `int` in Java.

#### `long`, `long long`, `unsigned long`, `unsigned long long`

A `long` in Java.

#### `float`

A `float` in Java.

#### `double`

A `double` in Java.

#### `java_object_t<N>`

An object of the class `N` in Java.

#### `java_string_t`

A `String` in Java.

#### `java_class_t<N, T>`

A `Class` in Java.

#### `java_array_t<T>`

An array in Java with elements of type `T`.

#### `java_byte_buffer_t`

A `ByteBuffer` in Java.

#### `const char *`

A `String` in Java represented as a `NULL`-terminated C string in modified UTF-8.

> [!NOTE]
> Values of type `const char *` can only be marshalled, as unmarshalling would need to allocate. Unmarshall to `java_string_t` instead.

#### `std::string`

A `String` in Java represented as a C++ string. Requires `<jnitl/std.h>`.

> [!NOTE]
> Marshalling a string that contains a `NULL` character, or unmarshalling `null`, fails with `std::invalid_argument`, or with a pending `IllegalArgumentException` when exceptions are disabled.

#### `std::optional<T>`

Either `null` or a value of type `T` in Java, where `T` is a reference type such as `std::string` or `java_object_t<N>`. Requires `<jnitl/std.h>`.

#### `std::vector<T>`, `std::array<T, N>`

An array in Java with elements of type `T`. Can only be used in type signatures, not marshalled. Requires `<jnitl/std.h>`.

## License

Apache-2.0
