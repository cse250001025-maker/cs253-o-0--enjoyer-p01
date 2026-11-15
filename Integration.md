I checked your current `structB` branch. **Your Structure B declarations and definitions match each other. The immediate blockers are in the shared headers.** I haven’t changed your repository.

I also corrected the headers in a separate temporary copy: your Structure B tests then passed, including 20,000 random insertions, with UndefinedBehaviorSanitizer enabled.

**1. Fix `include/types.hpp` first**

See [types.hpp](</media/kedar15418/88B8BB94B8BB7EEE/kEdAr/academix/3rd_Sem/CS 253/Project/include/types.hpp:7>).

| Line | Current issue | Required correction |
|---|---|---|
| 7 | `typedef Weight int;` is reversed | `using Weight = std::int64_t;` |
| 8 | `typedef NodeId int;` is reversed | `using NodeId = std::int32_t;` |
| 10 | Enum declares `Invlaid`, but callers use `Invalid` | Rename it to `Invalid` |
| 12 | Returns writable `char*` for string literals | Return `const char*` |
| 12 | Function defined in a shared header without `inline` | Make it `inline` to prevent multiple-definition linker errors |
| 15 | Success string is `"Ok"` | Use `"OK"` to match the protocol |
| 20 | Missing semicolon | `return "BAD";` |
| 24–28 | Cumulative counters use `int` | Use `std::uint64_t` to avoid overflow during large experiments |

The important declarations should become:

```cpp
using Weight = std::int64_t;
using NodeId = std::int32_t;

enum class status {Ok, Duplicate, Invalid, Cycle};

inline const char* toString(status s){
    switch(s){
        case status::Ok: return "OK";
        case status::Duplicate: return "DUP";
        case status::Invalid: return "BAD";
        case status::Cycle: return "CYCLE";
    }

    return "BAD";
}
```

**2. Add the two missing graph methods**

See [graph.hpp](</media/kedar15418/88B8BB94B8BB7EEE/kEdAr/academix/3rd_Sem/CS 253/Project/include/graph.hpp:25>).

Your Structure B code calls these methods, but neither currently exists:

```cpp
const std::vector<NodeId>& outNeighbours(NodeId v) const{
    return out.at(v);
}

const std::vector<NodeId>& inNeighbours(NodeId v) const{
    return in.at(v);
}
```

Add them under `public:`.

These are **accessor methods**, not new data members. They expose the existing `out` and `in` lists for reading without copying them or allowing callers to modify them.

Your other graph method names—`noVertices`, `noEdges`, `addVertex`, `hasEdge`, and `addEdge`—already match your Structure B calls, although several implementations need fixes below.

**3. Correct the remaining graph-header errors**

| Line | Current issue | Required correction |
|---|---|---|
| 28 | `std::ssize` requires C++20; project uses C++17 | `v>=0 && static_cast<std::size_t>(v)<W.size()` |
| 53 | `addEdge(NodeId u, NodeId, v)` has malformed parameters | `addEdge(NodeId u, NodeId v)` |
| 62 | Same malformed parameters in `removeEdge` | `removeEdge(NodeId u, NodeId v)` |
| 65–66 | Calls `eraseOne`, which has no definition | Implement the helper |
| 68 | Uses nonexistent `Status` | Change to `status::Ok` |
| 73 | Uses nonexistent `statu` | Change to `status::Invalid` |
| 77 | Uses lowercase `w`, but storage is uppercase `W` | Return `static_cast<int>(W.size())` |
| 80 | Method is misspelled `checkInavariants` | Coordinate a rename to `checkInvariants` |
| 86 | Declaration of `sum_out` is swallowed by the comment | Put `int sum_out = 0;` on its own line |
| 91 | Uses nonexistent `w[v]` | Change to `W[v]` |
| 95 | Uses nonexistent `inv[v]` | Change to `in[v]` |
| 117, 137 | Signed indices compared with unsigned sizes | Use `std::size_t` for these indices |

For `eraseOne`, add this under `private:`:

```cpp
static void eraseOne(std::vector<NodeId> &a, NodeId v){
    for(std::size_t i = 0; i<a.size(); i++){
        if(a[i]==v){
            a[i] = a.back();
            a.pop_back();
            return;
        }
    }
}
```

**4. Clarify what `DiGraph::addEdge()` guarantees**

This is a behaviour issue beyond compilation:

- It currently allows duplicate edges.
- It treats a self-loop as `Invalid`.
- It does not detect general cycles.

For the current architecture, agree that **`DiGraph` stores edges, while `IncrementalTopo` handles cycle detection**. Your DFS test deliberately constructs a cyclic graph through `DiGraph`, so general cycle rejection should remain in the ordering engine.

The storage layer should still reject duplicates and self-loops. Your Structure B method already checks these before calling it.

**5. Your counter fields are present**

These are already declared correctly by name:

```text
count.v_visited
count.edge_scan
count.v_reordered
```

They do **not** need new declarations. Their numeric types should be widened as described above.

Likewise, `order_at`, `pos`, `parent`, `epoch`, and the search buffers belong to `IncrementalTopo`; they should not be added to `DiGraph`.

**6. Application integration needs separate fixes**

See [buildGraph.hpp](</media/kedar15418/88B8BB94B8BB7EEE/kEdAr/academix/3rd_Sem/CS 253/Project/include/buildGraph.hpp:18>) and the application files.

| Mismatch | Required action |
|---|---|
| `BuildGraph::name()` returns `char*` | Prefer `const char*`; update implementations together |
| Application includes `build_graph.hpp` | Actual filename is `buildGraph.hpp` |
| Application calls `add_task()` | Interface declares `addTask()` |
| Application calls `crticalLen()` | Interface declares `criticalLen()` |
| Application calls `check_invariants()` | Interface declares `checkInvariants()` |
| Application calls `to_string(status)` | Shared function is `toString(status)` |
| Protocol declarations use `bo::app`; definitions use `bo` | Make namespaces match |
| Header declares `isUpdate`; implementation defines `is_update` | Choose one name |
| Factories such as `make_structB()` are called but undeclared | Add declarations and implementations |

Also, **`IncrementalTopo` is currently an ordering engine, not a `BuildGraph` implementation**. Its extra cycle-output parameter is intentional; an adapter still needs to connect it to the application.

Fix **`types.hpp` → `graph.hpp` → rerun your Structure B tests** first. The application fixes can follow without changing your ordering algorithm.