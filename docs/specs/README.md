# Olivia Specification

## Product scope

Olivia is a self-hosting software factory. Given a product specification, Olivia **must** be able to autonomously build, verify, maintain, and evolve the software it describes.

Olivia **must** support its own development through the same process it uses for other software products.

[One factory iteration](iteration.md) defines how Olivia selects a task, verifies and reviews a change, and publishes it.

## First use case

Olivia **must** [verify its own Markdown documentation](documentation-verification.md) so a broken local link can block an iteration before commit and push.
