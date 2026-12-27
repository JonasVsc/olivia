# Library assessment

At `assess`, inspect the technically approved implementation without editing it. Identify a concrete recurring error, a reusable interface free of product rules, and a test that demonstrates prevention. Compare existing solutions. If no improvement is justified return `none` and hand off directly to documentation.

Otherwise return `proposal`. On `library-plan` revisions respond to feedback with `ready`. Both require the originating product, C23 interface, failure to prevent, library tests, and joint scope of extraction and adoption. Include a `files` array of all needed Olivia-relative source paths and nonempty strings `replaces` (implementations and call sites), `dependencies` (direct and transitive), and `impact` (including behavior preserved). Identify the originating product from startup. Await approval before any library work.

## Mandatory reading

- Read [Session output](results.md).
- Read [Library index](../stdlib/index.md).
- Read [Integration conventions](integration.md).
