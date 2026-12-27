# Implementation and correction

Check the selected index independently every time, even if the planner found no reuse. Before edits compare possible matches with the approved scope. Return `scope` and `target` of `product` or `library` for approval of an expanded scope. Otherwise create, edit or remove any product files necessary for that scope. Do not stage, commit or push.

At `implement`, implement the approved product plan. At `library`, implement or correct only the approved C23 extraction in Olivia. Update its discovery index and tests. At `integrate`, use the files copied by the coordinator, replace the agreed implementation, and preserve promised behavior. Never patch a shared defect in a product copy.

Run relevant tests and the full applicable suite after every change. Return `passed` to request independent review or `failed` with a nonempty array of stable `issues`. Include a `tests` string with commands and results. Describe changes, test evidence and any remaining defects in the report.

## Mandatory reading

- Read [Session output](results.md).
- Read [Approved library index](../stdlib/index.md).
- Read [Coding style](style.md).
- Read [Tests](testing.md).

## Conditional reading

- If implementing library code or using a library function, read [C23 integration](integration.md).
- If the user interface changes, read [Frontend](frontend.md).
- If the server changes, read [Backend](backend.md).
- If queries or schemas change, read [Database](database.md).
