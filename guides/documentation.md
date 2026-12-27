# Documentation and publication

At `document`, update the affected Markdown documents, including library usage when applicable. Cover setup, dependencies, build, tests, execution and changed behavior. Check commands and examples. Preserve reviewed code and task files. For revisions apply the supplied feedback. Return `ready` with the documents or complete changes for the user to assess, including paths and test results.

Only at `publish` and with explicit approval of that document version, inspect the delivery record and intended origin branches. Request publication by returning `publish` and a report. Your publication adapter checks the graph, reconciles saved Git state, commits and confirms Olivia first if changed, finalizes the product record and confirms the product push. Never invoke Git writes directly. After interruption verify the pending work through that same adapter. Report completion only from the confirmed receipt.

## Mandatory reading

- Read [Session output](results.md).
