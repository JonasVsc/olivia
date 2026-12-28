# Normative language

Use these terms when you write or review an Olivia specification. In ordinary
instructions, use direct verbs such as "read" or "check."

## Keywords

Interpret the following uppercase keywords as described in RFC 2119.

| Keyword | Meaning |
| --- | --- |
| `MUST`, `REQUIRED` | Every conforming implementation must satisfy the requirement. |
| `MUST NOT` | No conforming implementation may exhibit the behavior. |
| `SHOULD`, `RECOMMENDED` | Follow the recommendation unless a specific reason justifies an exception and you understand the consequences. |
| `SHOULD NOT` | Avoid the behavior unless a specific reason justifies it and you understand the consequences. |
| `MAY`, `OPTIONAL` | An implementation can provide or omit the behavior. |

## Implementation-defined behavior

`Implementation-defined` means the behavior is part of the implementation
contract, but the specification leaves the policy to each implementation.
Implementations MUST document the selected behavior.

For example, a specification might leave the order of entries in a report
implementation-defined. An implementation that sorts entries by name would
document the sort key and direction, such as "The report lists entries in
ascending order by name."
