# Olivia 1.0 implementation

The coordinator, reading graph, role guides, initially empty C23 index, selective integration and publication adapter implement the workflow in [the specification](SPEC.md). The complete local check is `cmake -P tools/check.cmake`. The suite groups related scenarios and exercises multiple criteria per test.

| Requirement | Evidence |
| --- | --- |
| CA-01–18, user decisions and setup | [Host protocol](tests/test_cli.py), [task transitions](tests/test_workflow.py), [deliveries](tests/test_delivery.py) |
| CA-19–31, context selection | [Structural graph checks](tests/test_graph.py), [role index](AGENTS.md), [programmer conditions](guides/programming.md) |
| CA-32–42, task isolation and authority | [Versioned handoffs](tests/test_workflow.py), [publication scope](tests/test_publication.py) |
| CA-43–51, discovery and C23 use | [Mandatory role edges](tests/test_graph.py), [copy and isolated C23 execution](tests/test_library.py) |
| CA-52–60, revisions and defects | [Feedback and scope](tests/test_workflow.py), [correction and reintegration](tests/test_delivery.py) |
| CA-61–75, pauses and counters | [Retry and resumption scenarios](tests/test_workflow.py), [host recovery](tests/test_cli.py) |
| CA-76–88, publication and adoption | [Git recovery](tests/test_publication.py), [adoption and publication](tests/test_delivery.py), [provenance](tests/test_library.py) |
| CA-89–100, automatic validation | [Graph diagnostics and cache](tests/test_graph.py), [blocked tasks](tests/test_workflow.py), [interrupted publication](tests/test_delivery.py) |

## Remaining verification

Automated tests drive controlled responses through the host protocol. Actual fresh-session creation, interpretation of ambiguous reading conditions, scope judgment, review of C23 semantics and user consent depend on the configured Codex host and its agents. A live run needs two writable disposable repositories, an isolated-session host and authorized publication targets. The next review should exercise those interactions in a fresh project and compare the resulting task history with the approved versions. No external publication is needed to run the local checks.
