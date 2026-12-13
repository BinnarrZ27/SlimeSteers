# Private release procedure

1. Review docs/RIGHTS.md. A draft stays private to repository users with the appropriate access. Never use an existing release tag for a different build.
2. Update the version in the resource scripts, app, installer, INI, START-HERE and changelog. Add a matching release/vX.Y.Z.md using v0.8.2 as a template. Run the build and test steps in docs/BUILD.md. Check a clean install, upgrade and rollback on Windows.
3. Commit the reviewed tree on main. From a clean checkout with the same HEAD as origin/main, run the packager. The ZIP includes corresponding source and notices. Verify with Get-FileHash on Windows or sha256sum on Linux.
4. Open GitHub Releases → Draft a new release. Set the target to the exact tested commit, use the matching version tag, copy the notes, attach the ZIP and .sha256, and mark pre-release. Choose **Save draft**. The private setup helper also supports this initial draft via GitHub CLI.
5. Stop for explicit approval. Keep older assets and tags intact. Never change repository visibility as part of an upgrade. Keep older local builds separately until their own distribution checks pass.

No automated publication. Default GitHub source archives exclude built apps. Only attach the generated install ZIP and its digest. Check the [GitHub Releases guide](https://docs.github.com/en/repositories/releasing-projects-on-github/managing-releases-in-a-repository).
