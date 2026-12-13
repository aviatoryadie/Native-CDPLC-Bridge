# Native Bridge project instructions

This repository is dedicated to the Native Bridge project.

## Build installation requirement

For every new build installation performed for this project:

1. Commit and push the matching source and build configuration to this GitHub repository.
2. Record the build version, changes, validation results, and installation outcome in the release notes or build history. Clearly distinguish installed builds from builds tested successfully in the simulator.
3. Create a version tag and GitHub Release for each distributed installation build, attaching the installation package when available. Keep generated binaries out of source control.
4. Never upload credentials, Hoppie logon codes, local secrets, or private runtime logs.
5. Verify the GitHub update succeeded before reporting the installation workflow complete. If upload or authentication is blocked, report that explicitly.

Do not install a new build solely to initialize this repository.
