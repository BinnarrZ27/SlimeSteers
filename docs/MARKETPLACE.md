# VIper Marketplace assessment

**Decision — keep the VODKA package separate. No submission made.** The v0.8.2 ASI cannot pass the documented VIper intake checks as built.

| Topic | Documented path |
| --- | --- |
| Registration | Use GitHub sign-in on the [upload page](https://viper-mods.com/upload), supply a public source repo and store ID, and demonstrate repository write access. The project must pass intake and rights checks before a managed fork. |
| Package | New mods use the [Rust template](https://github.com/viper-mods/mod-template), pinned VIper dependency, lockfile, viper-mod.toml and prescribed GitHub Actions workflow. The store verifies the attested native x64 DLL. No manual ZIP or ASI upload path was documented. |
| Native code | Checks include VIPER_LINK, no entry point, no imports or TLS, no writable/executable section and a size below 8 MB. Inspection found a nonzero entry point and ten imported libraries in SlimeSteers.asi, including DirectInput and User32. Renaming the file cannot qualify it. |
| VODKA | VIper architecture mentions VODKA. That does not establish support for standalone VODKA ASI packages, mixed loaders or this mod. Coexistence is untested. |
| Companion | A launcher HTML settings page is optional. No approved path for shipping an external Windows Control Center or CMD installer was found. Ask maintainers before designing a port. |
| Assets | Manifest name and description, optional thumbnail and optional HTML UI. No mandatory trailer, banner or thumbnail dimensions were identified in the reviewed guide. The square graphic is a concept. |
| Updates | Change Cargo version, lockfile and versioned changelog. Merge a reviewed PR to the managed main branch. CI builds and attests the artifact, then the store checks provenance, structure, source and license before accepting a release or flagging it for review. |

Reviewed [writing a mod](https://github.com/viper-community/viper/blob/HEAD/docs/writing-a-mod.md), [mod repositories](https://github.com/viper-community/viper/blob/HEAD/docs/mod-repos.md) and [architecture](https://github.com/viper-community/viper/blob/HEAD/docs/architecture.md). Recheck at submission time. No store registration, public fork or integration is part of this pass.
