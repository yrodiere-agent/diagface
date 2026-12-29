Read [README.md](README.md) for the project’s purpose and current status.

- Keep requirements in [specs/core/requirements.md](specs/core/requirements.md). Use the spec-driven-development skill for requirement or technical design changes. When the skill is unavailable, update the relevant requirement and record consequential design trade-offs alongside it.
- Develop in C for Pebble Time 2 (`emery`). Keep other declared targets building when practical.
- After app changes, follow the [Pebble verification skill](.agents/skills/pebble-verify/SKILL.md), inspect the result and report what you tested.
- When given a watchface reference, describe its layout, typography, spacing and alignment before implementation, then check the rendered face against it.

The shared verification skill is maintained in yrodiere/diagface. Copy that file into event-alarm when updating it.
