#include "struct_a.hpp"

namespace bo {
std::unique_ptr<BuildGraph> make_structA() {
    return std::make_unique<StructureA>();
}
}
