# HTTP Server

This project served as an exploration of low level system concepts by attempting to optimize a basic HTTP server implementation. I learned about the epoll implementation in Linux and several other optimization techniques to try to maximize throughput. I learned that it isn't so easy to scale this performance up, and that has to do with the context switching bottleneck happening in the CPU. 

The most interesting part was learning about the object pooling strategy by creating my own connection pool. This preallocated a pool of objects that are recycled for handling connections, eliminating the heap allocation happening for each connection. I thoroughly used this optimization in my transaction ledger design attempting to achieve zero allocations where possible.

## Benchmarking
To attempt to fairly benchmark this implementation, I ran the server in a constrained docker container pinned on 4 cores to be isolated from wrk. I found that the largest performance gain was when handling larger payloads, because the elimination of copying the payload across system layers with `std::string_view` showed a noticeable reduction in p99 latency.

## Design Diagram

```mermaid
graph TD
    A[Incoming Connection] --> B[Non-blocking Socket]
    B --> C{epoll_wait}
    C --> D[Event Loop]
    D --> |Handle connection|E[Connection Pool]
    E --> F[Zero-Copy Parsing]
    F --> G[HTTP Response]
    G --> |Return pool|D
```
