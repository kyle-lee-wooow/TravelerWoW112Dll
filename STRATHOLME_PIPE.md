# Stratholme movement and loot pipe

Pipe: `\\.\pipe\TravelerRouteControl_PID_<pid>`.

## Movement

- `backto <x> <y> [facing [turn_deg_per_sec]]` returns `ok` or `error: ...`. Coordinates are raw
  world X/Y, without target-distance fitting. Facing is radians in [0, 2*pi),
  zero along +X, positive towards +Y. `healstate.player.facing` uses the same
  value and is null when the guarded read fails.
- Omitting facing captures the initial heading and requires a destination within
  0.5 world units of its backward ray. Explicit facing allows short arc segments,
  with the destination in the backward half-plane of the requested heading.
  Scene collision ray failure or blockage also rejects it.
  This checks line obstruction, not terrain navigation or server reachability.
- The client movement setter and Lua backward start/stop run on the game thread.
  A 20ms maintenance request checks arrival and crossing the waypoint end plane.
  Heading moves towards the requested value along the shortest angular path,
  at the requested 30-90 degrees per second (default 30; status turn_deg_per_sec).
  Speed updates on an identical active target do not restart motion. Invalid
  speed/extra arguments leave the current action unchanged. Tick elapsed time is
  capped at 20ms so delayed ticks cannot accumulate a sudden turn. A new segment
  updates the target without stopping/restarting backward motion or snapping
  facing. Arrival threshold is 0.5 world units. Actual scheduling
  and high-speed stopping accuracy require game testing.
- Repeating the same target and heading continues the current action. After
  arrival or manual cancellation the same command returns an error with its
  retained stop reason. Send stopmove
  to clear the remembered target before deliberately restarting it.
- A valid new backto replaces the old target. moveto and stopmove cancel it.
  Invalid commands preserve the current operation. Route playback/fishing must
  be stopped before starting backto.
- Manual keyboard movement uses GetBindingAction for letters, digits, arrows,
  Space, function keys and numpad digits, including modifiers. Right mouse press
  or both mouse buttons cancels conservatively. Exotic mouse/key bindings and
  non-window input sources still require validation. Cancellation releases the
  backward action before the original message proceeds, without reasserting it.
- Character/object changes stop the action. No player target selection occurs.
- Backward start/stop use the verified native movement controller action 0x20,
  bypassing the Lua movement wrappers. Startup must read movement bit 0x2 at
  player+0x9E8 before reporting ok (an already-arrived waypoint needs no movement).
  Startup first releases stale backward input, stops CTM, waits at least 40ms
  on later main-thread ticks, then presses backward. This avoids enqueueing stop
  and start together and ensures the controller sees a new press edge.
  Startup holds the action in `starting` for up to 750ms and verifies on later
  main-thread ticks (at least 20ms after press). The pipe worker waits for this
  result without blocking the game thread. Duplicate/updated segments do not
  reset the startup deadline. Failure releases the action and retains the reason.
  Loss of this bit stops the action with backward_state_lost rather than retrying.
- `backto status` returns JSON active, destination, heading, actual_facing,
  movement_flags, backward and status. Unavailable reads are null. The raw
  movement_flags here come from the authoritative CMovement pointer at
  player+0x118, flags at movement+0x40 (the client's own read path). This
  status is retained after arrived/passed_waypoint/manual_input/facing_failed,
  and includes native-start/stop or movement-state failures.
  Startup diagnostics include starting, startup_verified, startup_started_ms,
  startup_timeout_ms, flags_before, flags_after_call, controller_valid,
  controller_flags_after_call, action_mask and action_timestamp. Controller
  diagnostics describe the last press; movement_flags is the current live read.
  press_pending, pressed_at_ms and controller_flags_before distinguish CTM
  settling from native press/verification. Other physical movement inputs are
  not forcibly cleared. STRAFE_DLL_REQUEST remains deferred until backward
  movement is verified in game; no sideways fallback masks startup failure.
- Python supplies the arc geometry and successive headings. The DLL limits
  turning speed but does not generate a navigation path. Crossing the segment's
  end plane outside the arrival radius stops as passed_waypoint, not arrived.

## Exact hostile GUID casts

`castguid <spell name> <decimal uint64 guid>` runs on the game main thread.
Spell names may contain spaces/rank suffixes, with the final token interpreted
as the GUID. Before selecting anything it resolves the exact object, validates
unit type and nonzero health, then uses the same native attackability method
called by UnitCanAttack. Missing/dead/unattackable units return error.

The native GUID selection function is signature-checked, and the actual selected
GUID is verified before dispatch. Life and attackability are checked again after
selection because addon events can run. No name lookup or fallback is used.
The selected enemy remains selected. Existing cast retains its prior friendly
target behavior. Errors in Lua dispatch or client target rejection return error.
ok means successful dispatch, not confirmed damage/cast completion; use the
existing cast observer for cooldown/range/LoS/server outcomes. Runtime live/dead
same-name target and backward movement validation remain required in game.

## Ground spell destination

`rightclickworld <x> <y> [z]` confirms the current pending ground-target spell.
The command returns `ok` / `error: ...` through the existing main-thread
dispatcher. Invoke the spell first, then send this command once the ground
cursor is active. Coordinates are raw world coordinates.

With explicit z the exact XYZ is passed to the client terrain-target handler.
Without z the DLL casts a vertical scene ray at X/Y from player Z+8 to Z-40,
using the hit position. Failure returns an error requesting explicit z. For
bridges, stacked floors, roofs or large elevation changes, callers should use
an explicitly recorded XYZ to select the intended level.

The pending target mask must include a source/destination-location flag (0x60).
Without it the command returns an error and performs no click. Local executable
tracing established the target-state test at 0x6E48A0, destination handler at
0x6E60F0 (ECX=XYZ pointer, boolean AL result), and ray wrapper at 0x672170
(fastcall, four stack arguments). All three entry points have signature guards;
native calls have SEH fault handling. The existing selected-unit GUID is not
written. The command has no CTM or mouse-input fallback.

`ok` means the client accepted the pending destination, not server cast success.
Use the existing cast observer for range/line-of-sight/server rejection. After a
timeout or an outcome-unknown fault, inspect state instead of blindly repeating
a potentially consumed cast. Runtime validation of ground spells is outstanding.

## Loot parameters and status

### Persistent pass-by mode (game validation pending)

Pipe: `lootpass on [radius] [interval_ms]`, `lootpass off`, `lootpass status`.
Defaults: 4.5 world units scan radius / 50ms; bounds: 0.5-40 / integer 50-5000ms.
Pass-by requests trigger within 3 units, or within 4.5 units while approaching,
as measured by position-sampled velocity dotted with the corpse direction.
The configured scan radius remains an outer bound. Status reports interaction_radius
and approach_trigger_radius. Stationary/outgoing edge requests remain excluded.
Before LOOT_OPENED, pass-by no-response timeout is 400ms (status field
no_response_timeout_ms); from 400-600ms the same corpse retains its active
observer (waiting_late_response), without CloseLoot or switching GUID. Only at
600ms is it closed/released, allowing a retry 100ms later. This bounded grace
accepts late LOOT_OPENED without attributing it to a different in-flight corpse.
Responses later than the grace remain an unverified limitation of GUID-less events.
Out-of-range and interaction_failed also use 100ms
retry cooldown. Opened sessions still allow 3s for slot updates; legacy lootnear
keeps its previous timeout. Late server replies remain a game-test concern.
In game: `/run TravelerLootPass("on",4.5,50)` and
`/run TravelerLootPass("off")`. Observer functions become available after the
DLL's main-thread maintenance initializes. The mode defaults off. Repeated on
updates parameters without resetting GUID history or starting another task.

The DLL scans continuously, including when no corpse is nearby, and serializes
native corpse interactions. It issues no target-selection or movement command.
LootFrame callbacks are no longer intercepted. A brief window may appear; native
close behavior is preserved. Addons and combat/movement require game testing.
Every loot slot (including money/quest slots) is attempted once per session.
Bind confirmations are not accepted: `bind_confirmation_required` is reported;
remaining or locked slots yield closed_with_items/loot_window_blocked. Unknown
server failures remain game_error/no_loot_response rather than guessed causes.

Mode is exclusive with lootnear, stops on off, inventory full, logout, character
change, PLAYER_ENTERING_WORLD or PLAYER_DEAD. A single interaction failure is
recorded without disabling pass-by scanning. Temporary failures (out_of_range,
no_loot_response, loot_window_blocked, interaction_failed, disappeared,
game_error, closed_with_items) retry after 2s except the fast failures above,
or after at least 250ms when
1 world unit closer than the failed request. Successful/terminal GUIDs remain
skipped until a new off/on session. Bind confirmation is terminal for that GUID;
inventory full stops the mode. Runtime/observer/enumeration failures can stop it.
Only one corpse request is pending at a time. Repeated on preserves retry history.
Status adds retry_waiting (temporary-failure GUID count), enabled, radius, interval_ms, last_failure and
observed_max_success_distance (null before a success). The latter is distance
at request time for successful sessions, not a proven server distance limit.
Test 4.5/6/8/10 and 40+ corpses in game. All counters describe corpse sessions,
not item counts; partial sessions count as failures. attempted includes retries;
processed=succeeded+failed, so a failed then successful GUID contributes to both.
Timing fields: last_guid (decimal string), trigger_speed (sampled units/sec),
last_duration_ms, mean_duration_ms, max_duration_ms, pending_elapsed_ms and
last_transition. moving_failures counts each failure reason when trigger speed
exceeds 0.1 units/sec. Timing spans request through completion/failure, including
late-response grace. These measurements do not prove server-side movement rules
or guarantee manual-loot throughput. Concurrent/batch raw requests are not used:
the existing client event stream cannot reliably correlate concurrent corpses.

Legacy `TravelerLoot("all")`, `TravelerLoot("one")`, `TravelerLoot("stop")`
retain 200ms / 20-corpse / 4.5-unit defaults and their bounded batch behavior.

Extended Lua call:

```lua
TravelerLoot("all", 100, 40, 4.5)
```

Equivalent pipe command:

```text
lootnear all 100 40 4.5
```

Parameters are interval_ms 50–5000 (integer), per-round max_count 1–200 (integer),
and scan radius 0.5–40 (finite world units). All three must be supplied together.
Extended batches continue into subsequent rounds until no unattempted lootable
corpses remain, stop is requested, player changes or a terminal error occurs.
Already attempted corpses are not retried automatically. The radius controls
selection only; it does not extend server interaction range or move the player.

`lootnear stop` stops; `lootnear status` reads:

```json
{"running":false,"attempted":3,"processed":3,"succeeded":2,"failed":1,"reason":"completed","failures":{"inventory_full":1}}
```

Counters reset at the start of an accepted batch. attempted counts selected
corpses, processed=succeeded+failed, and any pending corpse is not processed yet.
Success requires observing empty loot slots. The observer marks completion
before calling CloseLoot; the main-thread state machine accepts that completion
without waiting for LOOT_CLOSED, which hidden frames may not deliver. The next
corpse is eligible on the next tick once interval_ms has elapsed since the last
request; there is no mandatory 3s timeout or 2s retry delay on success. Merely
closing a window does not imply success. Reasons can include inventory_full,
out_of_range, disappeared, game_error, closed_with_items, loot_window_blocked,
no_loot_response, interaction_failed, stopped, logged_out and character_changed.
Unknown server failures remain game_error/no_loot_response, not guessed causes.
Corpses outside the scan radius are not attempted or counted as failures.
Inventory-full stops a batch. Extended mode skips timed-out corpses after 3s.
The legacy overall 30s timeout remains for legacy calls.

## Verification status

Release x86 compiled. Lua observer tests cover old defaults, parameter limits,
success vs manual closure, and inventory-full reporting. Native facing read and
setter signatures were checked against the local client executable. Runtime
movement, high-speed arrival, input handling and server loot responses remain
unverified in game. No running WoW process was available during implementation.
The requested full-run enemies stability check also remains outstanding.
Existing enemies hostile/tapped remain null. enemies now includes dead and
lootable; see ENEMIES_PIPE.md for their exact read and null semantics. Full-run
enemies polling stability still requires game validation.

## Local special-creature icons

`highlight <decimal guid> <icon>` registers a local icon; `highlight clear`
removes all registered icons and hides their textures. Supported icons are
skull/star/circle/diamond/moon/triangle. Repeating a GUID updates its icon, with
a maximum of 64 registrations. Returns ok or error.

The renderer resolves each registered GUID to its current world position and
projects it using the active camera position, rotation basis, aspect ratio and
dynamic FOV. UI frames position the raid-icon textures relative to WorldFrame.
Updates run at the existing 20ms maintenance cadence. There is no nameplate
dependency or renderer distance cap; 44/113/129-yard targets use the same path.
Their objects must still be loaded by the client. Behind-camera and off-screen
positions are hidden. Dead/unresolved creatures, character changes and map
changes clear registrations. Nameplate settings are no longer changed.

The active camera getter (0x4818F0), perspective builder (0x5C3CC0), and camera
FOV getter have local-client signature guards. Projection matches the client's
perspective convention: vertical half-angle=fov/(2*sqrt(1+aspect^2)). Camera
basis vectors are checked for finite values, unit length and orthogonality.

`highlight status` returns a diagnostic JSON snapshot with renderer,
registered, projected, displayed, camera_ready, camera_error, camera_aspect,
camera_fov, head_offset, reason and entries. Camera aspect is read at camera+0x44;
the engine's 0xC7B49C value is its far clip plane. The camera is sampled by status
even when no GUID was successfully registered. Unavailable samples report null.
Each entry contains its GUID, reason and normalized screen_x/screen_y (origin at
bottom-left). Reasons include projected, behind_camera, off_screen,
invalid_projection, position_unavailable, health_unavailable, dead, guid_missing,
camera_unavailable and world_changed. UI update/read/visibility failures are
reported by the top-level reason. ok from registration means its initial
renderer update completed; check displayed and entries for on-screen results.

Current vertical anchor is a fixed 3-world-unit lift above the creature origin.
Very large/small models may need height calibration. No terrain occlusion test
is performed, so a projected marker may also appear over an occluded creature.
These are screen overlays, not server raid markers. They are local to this client.

Projection tests cover 44/113/129/250 units, rotated/pitched cameras, invalid
bases and off-screen/behind-camera rejection. Lua tests cover positioning,
atlas selection, texture reuse, visibility clearing and invalid coordinates.
Actual 44/113/129-yard in-game alignment, camera FOV and height remain to be
verified; there was no running WoW process during implementation.
