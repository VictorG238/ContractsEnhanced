# Contributing

Start with [AGENTS.md](AGENTS.md) and the [knowledge index](docs/INDEX.md). Before porting a fix, identify the Contracts executable by SHA-256, trace the equivalent path from its entry point and reproduce the problem on a local copy. Include commands, build identity, observations and remaining questions in the research log.

Use English for source, commits, tests and docs. Build for Win32 with CMake and put behavior in the owning module under `src/fixes/`. Register available fixes and document the INI key, default, test result and build scope. Keep the proxy's normal forwarding path usable with fixes disabled.

Create test copies under ignored `samples/local/`. Run original game installations through their official launcher. For the verified local Steam build an unmodified executable in an isolated test copy also starts with Steam already running. Keep assets, configurations, executables, dumps, saves and unredacted machine-specific logs from the game outside tracked files.
