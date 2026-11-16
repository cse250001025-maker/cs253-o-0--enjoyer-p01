#include "structure_b_graph.hpp"

namespace bo {

std::unique_ptr<BuildGraph> make_structB(){
    return std::make_unique<StructureB>();
}

} // namespace bo
