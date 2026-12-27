"""Entry point that can be called from an empty product without installing a package."""

from olivia.cli import main

if __name__ == "__main__":
    raise SystemExit(main())
