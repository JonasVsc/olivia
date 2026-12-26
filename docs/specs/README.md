# Olivia Specification

## Product scope

Olivia is a self-hosting software factory. Given a product specification, Olivia **must** be able to autonomously build, verify, maintain, and evolve the software it describes.

Olivia **must** support its own development through the same process it uses for other software products.

[One factory iteration](iteration.md) defines how Olivia selects a task, verifies and reviews a change, and publishes it.

The [factory readiness criteria](factory-readiness.md) define how Olivia demonstrates that it can repeat this process for another product and for itself.

[Product development and continuous improvement](product-development.md) defines how Olivia starts from a product's `SPEC.md`, maintains its documentation, uses its toolchain, improves the factory during development and demonstrates delivery of a playable game.

## First use case

Olivia **must** [verify its own Markdown documentation](documentation-verification.md) so a broken local link can block an iteration before commit and push.
