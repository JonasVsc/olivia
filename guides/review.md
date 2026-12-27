# Independent technical review

Consult the selected library index afresh. Compare actual changes and test evidence with the approved plan. Check edge cases, unintended behavior, unnecessary duplication, out-of-scope edits and test coverage. Reproduce failures and rerun relevant tests without modifying the candidate.

For `library-review`, check the exact proposed library change, its interface, tests and exclusive use of C23. For `integration-review` and product adoptions, verify relevance, complete dependency closure, source version, recorded paths and file bytes. Install prerequisites, build, test and run a clean copy without access to Olivia. Reject any local checkout dependency even when tests pass locally.

An `integration-review` can receive a failed test report. Reproduce the failure and identify whether the product or library needs correction. Return `rejected` with that target, or `scope` if the correction would exceed the approved plan. Approval requires a subsequent passing test run and a fresh review.

Return `approved` only after every check passes. Return `rejected` with stable `issues`, criterion, location and reproduction for each defect. For integration rejection include `target` as `library` for shared defects or `product` for usage defects. For a change requiring new scope use `scope` with that target. A later correction always requires another review.

## Mandatory reading

- Read [Session output](results.md).
- Read [Approved library index](../stdlib/index.md).
- Read [Tests](testing.md).

## Conditional reading

- If checking C23 library code or adoption, read [C23 integration](integration.md).
