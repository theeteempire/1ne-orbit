# 1ne Orbit

> **A new beginning — 1ne Orbit 1.0 is in development.**

1ne Orbit is the next generation of our Nintendo Switch 2 homebrew launcher, library and store. The previous AllNROStore / SW2 Store series is part of our history; its existing releases and source history remain available for reference.

## Introducing 1ne Orbit 1.0

A new identity, a new version series and a redesigned experience:
- A cinematic, animated orbital environment and a unified glass interface.
- A redesigned Launcher, Store, Games, Transfers, Files, Downloads and Settings experience.
- Clearer download and update management, including a planned Update All workflow.
- An emphasis on visual quality, responsiveness and preservation of existing application and transfer functionality.

The screenshots and design plans are still under development. **Version 1.0 has not been released yet.** The previous release archive remains accessible on the [Releases page](https://github.com/theeteempire/1ne-orbit/releases). We will publish a verified 1.0 build only after testing.

## Official Orbit Catalog

- [Orbit Catalog](https://github.com/theeteempire/orbit-catalog)
- [Live catalog JSON](https://raw.githubusercontent.com/theeteempire/orbit-catalog/refs/heads/main/catalog.json)

The catalog is separately maintained for Nintendo Switch 2 homebrew applications. Existing catalog and release history is preserved.

## Build

Requires devkitPro and the compatible Switch homebrew toolchain.

```sh
export DEVKITPRO=/opt/devkitpro
make -j4
```

See [LICENSE](LICENSE).
