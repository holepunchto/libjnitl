#include <assert.h>
#include <jnitl/std.h>
#include <vector>

int
main() {
  auto [vm, env] = java_vm_t::create();

  java_array_t<double> array(env, 3);

  array.copy_from(std::vector<double>{1.5, 2.5, 3.5});

  assert(array.slice() == std::vector<double>({1.5, 2.5, 3.5}));
  assert(array.slice(1) == std::vector<double>({2.5, 3.5}));
  assert(array.slice(0, 2) == std::vector<double>({1.5, 2.5}));
}
