@AGENTS.md

# Claude Code routing

- Project skills under `.claude/skills/` advertise their trigger conditions in their descriptions.
- Start engine investigations with `reverse-engineering`. Use `research-documentation` to record results.
- Before the first `mcp__rea__*` call of a task, load the `reverse-engineer-anything` skill (REA MCP) with the Skill tool, then discover the REA schemas with ToolSearch. See [agent tooling](docs/AGENT_TOOLING.md) for the fallback order.
