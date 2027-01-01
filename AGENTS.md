# Fellwater animation review

For combat or knight hand animation work, assign one independent agent named
`animation_guard` to follow the change through the final play check. Keep that
agent on review while the main agent edits and runs the game. The reviewer
uses the same capture as the main agent and never starts a second session.

Review the frames between key poses, including entry, impact, queued and
mixed cuts, release, guard, riposte, idle, locomotion, draw, stow, executions
and spell handoffs. Look for wrist flips, elbow jumps, finger and forearm intersections,
lost contact with the wrap, unexpected cropping and flat strikes. Use the
Development checks in README.md. Inspect the actual glove silhouettes in the
recorded frames as well as the measurements in the matching CSV.

Match runs by action and stroke time. A film number of zero can coincide
with a named screenshot. Check the neighbouring frames and the named capture
before reporting a jump. Account for elapsed time in the live duel. Check
whether either vambrace hides the hands or target even with a positive
screen margin. Check the thumb against the other fingers separately. For a parry,
look for the weapon contact event followed by the counter.

Report each unresolved finding with the action, time, film frame when available
and supporting measurement. Distinguish a warning from a visible defect.
Report missing coverage explicitly. Keep the reviewed Blender actions and
their exported tables together.

## Shared Codex weekly budget

- Across all chats combined, aim for 14.2 percentage points of the total weekly allowance per day, never per chat. Check actual remaining usage and reset time before starting tasks. Distribute the remaining allowance minus the 2-point reserve over the days left (14.0 points/day for a full seven-day window). Respect shorter usage windows if shown. Carry forward unused budget; never rely on early resets. At the daily budget, save work and defer new heavy tasks. At 5% remaining finish the critical path; at 2% stop heavy work and save. Preserve quality and necessary checks.
