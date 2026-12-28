# File safety

`CompressInPlace` and `DecompressInPlace` (`exesqueeze/safety.h`):

1. Refuse: missing, folder, symbolic link, hard link, read-only, locked or running, not a PE file.
2. Refuse signed files unless `allowSigned` is set (`SignedFile`).
3. Hold a handle that blocks writers.
4. Run the engine into a temporary file in the same folder.
5. Verify it (PE header, packed state, and `upx -t` after compression).
6. Swap with `ReplaceFileW`, keeping `<name>.bak` (`.1.bak`, `.2.bak` ...; never overwritten).

Processed files are never executed. The engine path must be absolute. The engine runs in a job object (one process, 2000 MB, killed with the application).

## Writing to another folder
`CompressToFile` and `DecompressToFile` leave the input untouched. The temporary file is created
next to the output, verified the same way, then moved without replacing: an existing file is never
overwritten.

## Limits
- This is not a sandbox: the engine has the rights of the user. The UI must not require elevation.
- Only embedded signatures are detected, not Windows catalog signatures.
- If the application is killed or the power fails, a `.tmp` file can remain. The original is untouched before step 6.
- The `VerificationFailed` path has no automated test.
- Use `CompressInPlace`, not `Engine::Compress`, on user files.
