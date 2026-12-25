# Technology stack for olivia verify (Informative)

Use **stable Rust, edition 2024**, for the [documentation verifier](../specs/documentation-verification.md). Cargo builds the `olivia` executable and runs tests. Use **pulldown-cmark 0.13.6** with default features disabled for Markdown parsing. Keep file traversal, path handling, and argument processing in the Rust standard library.

This gives the factory a native Windows executable it can run offline without starting a build or writing to the checkout. Rust requires a compiler and linker for development. Both worked here with Rust and Cargo 1.100.0 on `x86_64-pc-windows-msvc`.

## Parser behavior

Use [Parser::into_offset_iter](https://docs.rs/pulldown-cmark/latest/pulldown_cmark/struct.Parser.html#method.into_offset_iter) to pair Markdown events with source byte ranges.

- Inspect opening `Link` and `Image` events with `LinkType::Inline`. Use the start offset and a table of line starts to report one-based lines. Code examples produce no link events.
- Keep the source text for diagnostics. The event range covers the full link or image, and the parser can decode its destination. For example, `a&amp;b.png` becomes `a&b.png` in `dest_url`. Extract the original destination from the source range when reporting an error.
- Check the source marker of each `Heading` event. The parser also recognizes underlined headings, which the specification excludes. Use the visible inline text of accepted headings and apply Olivia’s anchor and duplicate rules.

## Build and test

When creating the CLI, add the dependency below to `Cargo.toml`, generate `Cargo.lock` with `cargo generate-lockfile`, and commit both files.

```toml
[dependencies]
pulldown-cmark = { version = "0.13.6", default-features = false }
```

After that initial setup, run these commands from the repository root. Only the dependency fetch needs network access when the cache is empty. [Cargo’s frozen mode](https://doc.rust-lang.org/cargo/commands/cargo-build.html) keeps the build and tests offline with the recorded dependency versions.

```powershell
cargo fetch --locked
cargo build --frozen
cargo test --frozen
```

Use Rust’s built-in test harness for unit tests and Cargo integration tests. Run the compiled CLI against the [acceptance cases](../specs/documentation-verification.md#acceptance-cases) in temporary directories and assert exit status and diagnostics. Once implemented, run `.\target\debug\olivia.exe verify` directly on the repository.
