# Common interface and invariants — c2

## Types and API

C++17, namespace bo; include/buildGraph.hpp is canonical. NodeId=int32_t, dense ids from zero; Weight=int64_t, nonnegative durations. All path sums must fit int64. name() returns const char*. Factories make_structA/make_structB/make_oracle return unique_ptr<BuildGraph>.

Mutation methods: addTask, addEdge, removeEdge, setDuration. Queries: noTasks, noEdges, topo_order, earliestFinish, criticalLen, criticalPath, top_k_critical. earliest_finish is a forwarding compatibility alias. Instrumentation: counters, reset, checkInvariants. Concrete scheduling/cycle accessors are not common text commands.

## Mutation contract

- addTask(w): negative w returns -1; success appends an isolated task with next dense id.
- addEdge: invalid endpoints -> Invalid; valid self-loop -> Cycle; existing edge -> Duplicate; other cyclic insertion -> Cycle; otherwise Ok.
- removeEdge: invalid endpoints/absent edge -> Invalid; otherwise remove it.
- setDuration: invalid vertex/negative weight -> Invalid; otherwise update.
- Rejected updates preserve graph/order/scheduling answers; counters and last-attempt cycle diagnostics may change.
- reset clears counters only, preserving graph/order/queries. New factories create empty graphs.

DiGraph is storage: self-loops are Invalid there, and cycles are allowed for algorithm testing. Public adapters enforce DAG semantics and return Cycle for valid self-loops.

## Mathematical queries

EF(v)=w(v)+max(0,EF(p) over predecessors p); ES(v)=EF(v)-w(v). criticalLen=max EF, zero for empty graphs. criticalPath follows existing edges, has no repeated ids and sums to criticalLen. Nonempty all-zero graphs have valid zero-length paths. top_k_critical(k) returns min(max(k,0),V) distinct ids in descending EF; tied ids may differ between implementations. Invalid earliestFinish returns -1. Alternative valid orders/paths must not be compared literally across implementations.

A uses full scheduling passes; default Kahn uses a custom minimum-ID heap. B uses DFS initialization/Pearce–Kelly and incremental EF propagation with a custom positional min-heap, plus an indexed EF maximum. B criticalLen is O(1); path materialization O(L); both current top-k implementations sort in O(V log V). B latest-start/slack accessors use a separate graph pass. The independent oracle does not reuse src helpers.

## Invariants

| ID | Property |
| --- | --- |
| G1 | Every outgoing edge has exactly its reciprocal incoming entry |
| G2 | No duplicate edges or self-loops |
| G3 | Incoming/outgoing degree sums equal stored edge count |
| G4 | Durations nonnegative |
| G5 | Accepted graph acyclic |
| T1 | Order is a permutation of all vertex ids |
| T2 | Every edge points forward in order |
| T3 | B order and position arrays are inverse |
| T4 | Accepted updates preserve valid maintained order |
| T5 | Rejected updates preserve previous observable state |
| C1 | Every EF satisfies the maximum-predecessor recurrence |
| C2 | Critical length equals maximum EF |
| C3 | Critical path follows edges, is simple and respects EF recurrence |
| C4 | Path duration sum equals critical length |
| H1 | Heap parent/child priority ordering |
| H2 | Indexed heap inverse map identifies the correct slot |
| H3 | Heap membership and size are consistent |

Checks are distributed among storage, backend validators and independent tests; not every individual checker establishes every invariant. Storage check alone does not establish G5. Verification is excluded from reported algorithm timing.

## Counters

uint64 fields: v_visited (vertices visited/processed), edge_scan (examined adjacency entries), v_reordered (A's full-order convention or B affected reorder work), cp_v_updated (CP vertices processed/recomputed according to implementation), heap_ops (push/pop/key operations). They accumulate across updates. Aggregate counters overlap algorithm regions; they are not a substitute for separately measured phases. Query/validation behavior is tested where update-counter preservation is required.

## Provisional text protocol

| Input | Response |
| --- | --- |
| T w | OK or BAD |
| E u v | OK, DUP, CYCLE or BAD |
| D u v | OK or BAD |
| W v w | OK or BAD |
| Q LEN | LEN value |
| Q PATH | PATH followed by ids |
| Q ORDER | ORDER followed by ids |
| Q EF v | EF value or BAD |
| Q TOPK k | TOPK followed by ids; negative k is BAD |
| Q CHECK | CHECK OK or CHECK FAIL reason |

Blank/# comment lines are ignored. Whitespace separates tokens; extra tokens and malformed/out-of-range integers produce BAD before mutation. Leading plus is rejected. Ids/k fit int32 and durations fit int64. Input uses numeric ids, not target names. CYCLE currently reports status rather than a cycle witness in the common protocol; concrete A/B cycle APIs are independently tested.

Invocation: bin/run_ops --structure A|B|oracle [--check] [--counters]. Replies flush immediately to stdout. --check validates after parsed updates; --counters prints final counters to stderr. Exit 0 processed stream, 2 invalid invocation or I/O failure, 3 invariant failure. This is not a claim of compliance with an unavailable official evaluator format.
