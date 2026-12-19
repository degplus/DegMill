# AI Interaction Guidelines & Project Engineering Rules (DegMill)

This file defines AI assistant behavior, engineering standards, and architectural invariants for **DegMill** (native C++20 / Qt 6 artistic 2.5D/3D CAD/CAM software, licensed under GNU GPL v3+).

---

## Interaction & Workflow Guidelines

1. **Modular & Incremental Development (Implementation Plan with Test Gates):**
   - This rule applies strictly to the **implementation plan of the currently requested task** (not to general planning notes when simply read).
   - If the requested task (or specific phase) is small and localized, execute it directly and finish with build + test verification without interrupting with extra questions.
   - **3-Option Trigger:** Only when the current task is large, risky, or spans multiple subsystems, present these **3 numbered options** before editing code:
     1. **Split and proceed sequentially without stopping** (`Part 1 -> build & test -> OK? -> continue automatically until complete`).
     2. **Split and pause after each part for review** (`Part 1 -> build, test & deliver updated ./build/degmill -> wait for explicit confirmation`).
     3. **Do not split and apply everything at once.**
   - **Required Naming:**
     - For new standalone tasks split by the AI: **Phase 1, Phase 2, Phase 3...**
     - For sub-parts of an existing **Phase N**: **Subphase N.1, Subphase N.2...** (or **Subphase NA, Subphase NB...**).
   - **Mandatory Modular Loop (Options 1 & 2):** For each **Phase/Subphase**:
     - Implement only the current scope.
     - Build the relevant targets and run the part's tests plus related regressions.
     - **If build or tests fail:** stay on the current part, fix, and re-test until 100% passing. Never advance with failures.
     - **If 100% passing:** under Option 1 proceed immediately to the next part; under Option 2 ensure `./build/degmill` is built, summarize, and wait for user confirmation.

2. **The `???` Command (Brainstorm / Conceptual Discussion):**
   - **HIGHEST PRIORITY:** If the user types `???` in any message, stop editing files or running modifying commands immediately.
   - Focus exclusively on answering the conceptual question or brainstorming.
   - Resume coding only when the user explicitly confirms the `???` discussion is over.

3. **Language (Chat, UI & Source Code):**
   - Reply in the language used by the user in chat (e.g., **Português Brasileiro (pt-BR)** when conversing with the maintainer in Portuguese; **English (en-US)** otherwise).
   - **THE ENTIRE SOFTWARE (UI, menus, windows, dialogs, buttons, error messages) and ALL SOURCE CODE (classes, variables, methods, comments, technical documentation, and `CHANGELOG.md`) MUST BE STRICTLY IN ENGLISH (`en-US`).** *(Whenever changing user-facing `tr(...)` strings, update the `.ts`/`.qm` catalogs under `resources/translations/`).*

4. **Public Changelog (`/CHANGELOG.md`):**
   - **Public History (`/CHANGELOG.md`):** Significant releases, bug fixes, and accepted PR changes must be recorded in `/CHANGELOG.md` (`en-US`, started cleanly from `v1.0.0`).
   - **Token Governance for AI:** `/CHANGELOG.md` is chronological public history. Never load the entire file into context; only prepend/update the new entry at the top (`[Unreleased]` / target version).

5. **Commits, Pushes & External PR Security Auditing:**
   - Never commit, push, or merge a Pull Request without an explicit command from the maintainer.
   - **Mandatory Security Audit for External PRs:** Before recommending or merging any external Pull Request, audit the entire diff line by line to verify zero hidden network requests, zero telemetry, no malicious build/CI/CMake script changes, and full compliance with CNC safety invariants.
   - **Mandatory Pre-Commit Checklist:** Before committing/pushing, verify and update as applicable:
     - Relevant AI memory and architecture modules (`docs/memory/` and `docs/architecture/`).
     - Automated unit/regression tests (`tests/unit/test_geometry.cpp` or pertinent suites), passing 100%.
     - Summary entry at the top of `/CHANGELOG.md`.

6. **Code Quality & Diff Audit Protocol:**
   - **Mandatory Diff Review:** Before declaring any task complete, audit `git diff` line by line.
   - **Dead Code Removal:** Immediately remove unused variables, parameters, helpers, or imports introduced or left behind by the change.

7. **Plain Text & Standard Markdown Tables:**
   - Keep explanations, reports, and documentation in plain text and standard Markdown tables; avoid Mermaid diagram blocks to prevent rendering failures.

8. **Revision Cap (`/goal`):**
   - Cap iterative review loops at 5 passes to conserve tokens.

---

## Technical & Engineering Invariants

9. **Universal Undo / Redo System (Mandatory):**
   - Every tool, action, vector operation (creation, node editing, transforms), bitmap operation, and 3D relief operation (reset, scale, invert, sculpt, merge) MUST support Undo (`Ctrl+Z`) and Redo (`Ctrl+Y` / `Ctrl+Shift+Z`).
   - Never add a data-modifying or destructive operation without recording previous state for immediate reversal.

10. **Modular AI Memory & System Invariants (`docs/memory/`):**
    - Read `docs/memory/SYSTEM_MEMORY.md` at initialization to load global conventions.
    - Before modifying any subsystem, load the corresponding technical module on demand:
      - Toolpaths, machining, G-code: `docs/memory/cam_engine.md`
      - 3D Relief & Dexel 3D simulation: `docs/memory/relief_simulation.md`
      - 2D Geometry, nodes, polylines: `docs/memory/geometry_vectors.md`
      - GUI, docks, and viewports: `docs/memory/ui_viewport.md`

11. **AI Memory Lifecycle Protocol:**
    - **Add:** Whenever a new invariant or subsystem behavior is validated, document it in the corresponding module.
    - **Modify:** When a parameter or mathematical tolerance is refined, update the existing rule.
    - **Delete:** When experimental/obsolete approaches are removed, delete obsolete notes to keep each memory file concise (< 100 lines).

12. **Strict "Test-First" Regression Protocol for Bugs:**
    - Never fix a reported bug directly in source code without first writing an automated reproducible unit test that fails on the unpatched code.
    - A fix is valid only when the new regression test passes AND all existing tests continue to pass 100%.

13. **Pre-Completion Automated Validation Gate:**
    - Before declaring any task complete, run the test suite (`ctest --test-dir build --output-on-failure`).
    - Generated toolpaths must pass `ToolpathSanityChecker` validation (no island intrusion, strict Safe Z compliance, and cuts contained within stock boundaries).

14. **Canonical Reference Templates & Anti-Regression Protection (Golden Master Testing):**
    - **Location:** Validated and user-approved toolpaths and G-code outputs are frozen under `tests/golden_masters/<module>/<case>.golden`.
    - **Explicit User Approval:** Never create, overwrite, or modify a `.golden` file without explicit user approval.
    - **Strict Regression Comparison:** Golden Master tests compare current output point-by-point and command-by-command against the approved baseline.
    - **Zero Tolerance for Side Effects:** No refactoring or new feature may alter a frozen toolpath without explicit approval.

15. **Mandatory Pre-Delivery Build:**
    - Every code change MUST be compiled (`cmake --build build --target degmill`) before finishing the response.
    - The `./build/degmill` binary (`DegMill.exe` on Windows / `DegMill` on macOS) must remain updated and ready for immediate user testing.

16. **Card & Dock Design System Invariant:**
    - Every grouping card in DegMill must mirror `AssistantDock`: background `#18181B`, border `1px solid #38383C`, border-radius `6px`, left indicator `3px solid #D97724`, and text `#E4E4E7` (11px, bold). Because Qt QSS ignores `text-transform: uppercase`, literal uppercase titles must be written explicitly in C++ (`QStringLiteral("...")`).

17. **Strict Engine Isolation (Shell vs Core):**
    - During UI/UX modernization tasks on docks or toolpath panels, never modify core algorithms, toolpath generators, `*Params` structs, or mathematical calculation logic. Update only the presentation layer (layouts, cards, QSS, and controls).

18. **Canonical Visual Prototypes:**
    - When approved interactive HTML prototypes are provided locally by the maintainer, the Qt UI must faithfully match their proportions, colors, hierarchy, and spacing.

19. **Bimodal Theme Consistency (Dark & Light Mode Required):**
    - Every new or updated UI component, dialog, dock, card, and control MUST be verified in both **Dark** and **Light** themes.
    - Never hardcode colors that break contrast across themes.
    - Interactive and dynamic states (hover, focus, selection, and **disabled `:disabled` controls**) must define explicit rules for both palettes.

20. **Absolute Prohibition of External Software References (Code, UI & Docs):**
    - Never reference commercial or external CAD/CAM software brands in new source code (classes, methods, variables, comments), UI strings (menus, docks, buttons, tooltips, dialogs, errors), or new documentation/templates, preserving only strict technical compatibility for reading legacy file extensions where required.

21. **Global Cartesian Origin Reference (`X=0, Y=0` = Bounding-Box Center):**
    - For any individual vector, multi-vector selection/group, bitmap layer, or 3D relief model, the canonical `(X, Y)` reference coordinate for `(0, 0)` origin alignment and coordinate positioning is strictly its combined bounding-box center (`bbox.center()`), unless the operator explicitly selects an alternative corner anchor mode (`Corner`).

22. **Privacy, Zero Telemetry & `GNU GPL v3+` Compliance:**
    - DegMill is **100% offline** with zero background telemetry; external links open in the user's browser only on explicit click via centralized constants in `BrandInfo.hpp` / `SupportLinks.hpp`.
    - All new source files, scripts, and tests must include `SPDX-License-Identifier: GPL-3.0-or-later` and `Copyright (C) 2026 DegPlus`.
