# Unreal Engine — Version Reference

| Field | Value |
|-------|-------|
| **Engine Version (Prototype)** | Unreal Engine 4.26.2 |
| **Engine Version (Production)** | Unreal Engine 5.7 (planned) |
| **Current Phase** | Prototype |
| **Project Pinned** | 2026-04-29 |
| **Last Docs Verified** | 2026-04-29 |
| **LLM Knowledge Cutoff** | May 2025 |

## Knowledge Gap Assessment

### UE 4.26.2 (Current — Prototype Phase)
**Risk Level: LOW** — UE 4.26.2 (Dec 2020) is fully within LLM training data.
No reference docs needed for API guidance during prototype phase.

### UE 5.7 (Planned — Production Phase)
**Risk Level: HIGH** — UE 5.7 (Nov 2025) is beyond LLM training cutoff.
Reference docs will be populated when upgrade occurs via `/setup-engine upgrade 4.26.2 5.7`.

## Post-Cutoff Version Timeline (for future upgrade)

| Version | Release | Risk Level | Key Theme |
|---------|---------|------------|-----------|
| 5.4 | ~Mid 2025 | HIGH | Motion Design tools, animation improvements, PCG enhancements |
| 5.5 | ~Sep 2025 | HIGH | Megalights (millions of lights), animation authoring, MegaCity demo |
| 5.6 | ~Oct 2025 | MEDIUM | Performance optimizations, bug fixes |
| 5.7 | Nov 2025 | HIGH | PCG production-ready, Substrate production-ready, AI assistant |

## UE 4.26.2 Key Features (Prototype Phase)

- **Rendering**: Deferred Rendering, ray tracing support
- **Physics**: PhysX
- **AI**: Behavior Trees, EQS (Environment Query System)
- **Animation**: Sequencer, Control Rig, Animation Blueprints
- **UI**: UMG (Unreal Motion Graphics)
- **Build**: Unreal Build Tool (UBT), Unreal Automation Tool (UAT)

## Upgrade Trigger

When the core stealth gameplay loop is validated through prototype playtesting,
run `/setup-engine upgrade 4.26.2 5.7` to:
1. Audit existing code for API changes
2. Update VERSION.md to UE 5.7
3. Populate full breaking-changes.md and deprecated-apis.md
4. Plan MetaHuman/Nanite/Lumen migration

## Verified Sources

- UE 4.26 docs: https://docs.unrealengine.com/4.26/
- UE 4.26 release notes: https://docs.unrealengine.com/4.26/en-US/WhatsNew/Builds/ReleaseNotes/4_26/
- UE 5.7 docs (for future): https://docs.unrealengine.com/5.7/
- Migration guides: https://docs.unrealengine.com/5.7/en-US/upgrading-projects/
