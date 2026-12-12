# Changelog

All notable changes to OpenSquadron are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

Categories: `Added`, `Changed`, `Fixed`, `Removed`, `Breaking` (changes of the `scoundrel_api` contract).

## [Unreleased]

### Changed

- The build no longer needs the game executable (`build.ps1 -GameExe` and the
  `OsqGameExe` build property are gone). The game reads the data it needs from
  `Rogue Squadron.EXE` v1.01.00 at start, from the working directory or the
  folder of `OpenSquadron.exe`. Without it a Release build shows a message and
  exits; a Debug build runs with placeholder data.
