# Changelog

Format based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added
- Questions about several web pages at once: optional `pages` in `/api/chat` (up to 8). The passages that fit the question are chosen without calling the model, and each statement cites its page.
- `POST /api/models/unload`: gives back the memory of the model without waiting for `keep_alive`.

## [0.5.1] - 2026-12-31

### Added
- Notice: Quickzap is under development and can make many mistakes.

## [0.5.0] - 2026-12-31

### Added
- Corrections are noticed in the conversation itself and checked in the background.
- Reliable sources (public bodies, universities, encyclopedias, news agencies, official documentation; the user can add sites): the browser searches and only those pages are read.
- Factual questions are researched before answering. What is proven and does not change with time is kept.

## [0.4.0] - 2026-12-31

### Added
- Search mode (`POST /api/search`): short, cited answer from the results the browser has on screen, for any chat model. A verified correction goes first.

## [0.3.1] - 2026-12-31

### Added
- A corrected question is recognized when asked in other words: the model writes equivalent questions, and the user can add or delete them.
- Doubtful matches are settled by the model before the correction is used.

### Fixed
- A correction about one thing could be used for a similar question about another (different name, place or figure).

## [0.3.0] - 2026-12-31

### Added
- Selective RAG over documents and verified corrections (SQLite FTS5, no dependencies): notes are only added when they match the question.
- Corrections with corroboration: a literal quote from Wikipedia or from two different sites, or the user's confirmation. Contradictions are detected and never used.
- Export and import of verified facts; imported ones start as pending.
- `/api/memory/*` endpoints, optional `page` in `/api/chat`, `use_memory` and `check_online` settings.
- Qwen 3.5 models (now the recommended ones) and detection of AMD cards on Linux.

### Changed
- Reasoning models answer directly (`think: false`).

## [0.2.0] - 2026-11-15

### Added
- CPU, RAM (total and available), GPU, and VRAM detection; on Apple Silicon, unified memory is estimated.
- Model and quantization recommendation (Q4/Q5/Q8) based on available resources; never recommends a model that does not fit. Lightweight models (0.5B, 1.5B) for modest computers.
- Phase-by-phase benchmark: connection, model, cold load, real generation, memory, stability; tokens/s and time to first token.
- Errors classified into installation / download / model load / generation, with suggestions; retry at every wizard stage.
- Statistics panel (▦) and comparison of measured models.
- Per-reply metrics (tokens/s, first token, total time) saved in SQLite.
- `hardware`, `bench`, `bench-compare`, and `models` commands; 8-question quality battery (`bench --quality`).
- `num_ctx` setting (4096 by default) for predictable memory.
- Publishing documentation: README, CONTRIBUTING, troubleshooting guide, models, benchmarks, third-party licenses, secret scanner.

### Changed
- Internet status is checked in the background and never blocks `/api/status` (it could previously take up to 1.5 s offline); "checking" is shown while the status is unknown.
- The wizard's "Test" step uses the benchmark; the "The model replied: …" message is kept.
- If the port is busy, a message with the solution is shown instead of a technical error.

### Removed
- `/api/setup/test` endpoint (replaced by `/api/benchmark`).

## [0.1.0] - 2026-11-14

### Added
- Local chat with Ollama, history in SQLite, model selector, download with progress bar.
- Installation wizard (Ollama, model, test), `doctor`, `setup.ps1` / `setup.sh` installers, double-click launcher.
- Protection against cross-origin requests (Host/Origin).
