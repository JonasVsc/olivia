# Working with Olivia

Read this index first at every invocation. Use the role and stage in startup to select your guide. Then open only the supplied task input and follow the reading rules in every document reached. A session starts fresh, including on retries.

Only declarations in the two reading sections below create instructions. A mandatory section uses one line of the form `- Read [label](relative.md).` A conditional section uses `- If condition, read [label](relative.md).` Resolve paths from the declaring file. Use forward slashes, no spaces, query or fragments. Reserve square brackets for labels. Other links and fenced examples do not direct reading.

Evaluate every condition independently. Follow every applicable path. A false condition disables only its edge. If unclear, inspect relevant project files first and reassess. If uncertainty remains, follow the reference as a precaution. This grants no additional scope. Any relevant project file may be inspected, even if omitted from a plan.

For paths under `stdlib/`, use the startup revision when set. Read each such document with `git -C <olivia> --no-replace-objects show <revision>:stdlib/index.md` or substitute the referenced path. Otherwise read from disk. Check the live proposed change separately when reviewing an extraction.

## Conditional reading

- If your role is planner, read [Planning](guides/planning.md).
- If your role is programmer, read [Programming](guides/programming.md).
- If your role is reviewer, read [Independent review](guides/review.md).
- If your role is specialist, read [Library assessment](guides/stdlib.md).
- If your role is documentation, read [Documentation and delivery](guides/documentation.md).
