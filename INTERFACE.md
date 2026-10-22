# Common Interface and Invariants

This document defines the shared, language-neutral contract for the build
ordering and critical-path components. Implementations may choose their own
internal representations, but must preserve these behaviors.

## Data model

- **Task ID:** A unique, stable, totally ordered identifier.
- **Task:** A task ID and a nonnegative duration.
- **Dependency:** A directed edge `u -> v`, meaning task `u` must finish before
  task `v` starts.
- **Graph:** A set of tasks and dependencies. Dependencies do not carry
  durations; durations belong to tasks.
- **Order state:** A graph together with a permutation of all task IDs and a
  position lookup for that permutation.

An empty graph is valid. A graph used for scheduling must be acyclic.

## Operations

The following signatures are illustrative pseudocode, not a language-specific
ABI.

```text
add_task(graph, task_id, duration)
    -> Added | DuplicateTaskId | InvalidDuration

add_dependency(graph, prerequisite_id, dependent_id)
    -> Added | AlreadyPresent | UnknownTask | SelfDependency | WouldCreateCycle(cycle_witness)

topological_order(graph)
    -> Acyclic(order) | Cyclic(cycle_witness)

critical_path(graph, valid_order)
    -> CriticalPathResult

insert_dependency(order_state, prerequisite_id, dependent_id)
    -> Added | AlreadyPresent | UnknownTask | WouldCreateCycle(cycle_witness)
```

`topological_order` returns every task exactly once. When more than one task is
available to be emitted, choose the smallest task ID first, making the result
deterministic.

`critical_path` returns:

```text
CriticalPathResult {
    project_duration,
    earliest_start[task_id],
    earliest_finish[task_id],
    critical_tasks,
    representative_critical_path
}
```

The earliest start of a task with no prerequisites is zero. Otherwise it is the
maximum earliest finish among its prerequisites. Earliest finish is earliest
start plus task duration. Project duration is the maximum earliest finish
(zero for an empty graph). `critical_tasks` contains every task that belongs to
at least one longest-duration path. If multiple representative paths are
possible, return the lexicographically smallest task-ID sequence. A supplied
order must be a valid topological order of the same graph; otherwise the
operation reports invalid input rather than returning a result.

`insert_dependency` maintains a valid topological order incrementally using the
Pearce-Kelly approach. A successful insertion may reorder tasks but must not
recompute the entire order from scratch. If the edge already exists, return
`AlreadyPresent` without changing state. If the edge would create a cycle,
return a witness and leave both the graph and order unchanged.

`add_dependency` applies the same validation and atomicity rules to a graph
without a maintained order.

## Invariants

1. Every task ID in a graph is unique and every task duration is nonnegative.
2. Every dependency endpoint refers to a task in that graph; self-dependencies
   are invalid.
3. The maintained order contains every task exactly once.
4. For each dependency `u -> v`, `position[u] < position[v]`.
5. Every successful dependency insertion preserves invariants 1–4.
6. A rejected insertion leaves the graph and maintained order unchanged.
7. Duplicate task IDs are rejected; repeated dependency insertion is
   idempotent.
8. Results are deterministic for the same graph and, for incremental updates,
   the same insertion sequence.
9. Critical-path calculations use task durations and dependency constraints;
   zero-duration tasks are valid.

## Error and cycle reporting

An operation must distinguish invalid input, unknown IDs, duplicate entries,
and cycle detection in its result. A cycle witness is a sequence of task IDs
that follows directed edges and closes back on its first task. Failure must
not be represented as a successful empty order or a default critical-path
result.