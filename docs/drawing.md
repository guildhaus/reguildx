# Drawing between ticks

The simulation steps in ticks of 14 ms (docs/simulation.md, the fixed sim tick), about 71 a second; a display shows
frames at its own rate. Each frame draws the moving objects, their vertex animations and the effects between the
last two ticks, as far as the wall clock has come towards the next one, and moves the camera by the frame's time. All
of it is presentation: the simulation never reads it, so the logs, the recordings and their replays are the same at
any frame rate.

## The rule

Nothing shared reads the blend clock (`tb_Alpha`, `d3_DrawAlpha`), the drawn time (`d3_DrawTime`, `d3_DrawTicks`),
the frame clock (`tb_FrameClock`, `tb_FrameTicks`, `tb_ClockTicks`), the camera (its place, its flight,
`cameraMatrix`) or a draw-only field (below). The screen's readers that take the drawn matrices (picking, the screen
boxes, the band selection) are this machine's input, and what they pick becomes a player command, which carries no
matrix.

## The blend clock

Each frame computes `tb_Alpha` (tb.c `tb_FrameAlpha`, src/zig/drawclock.zig), the share of the way from the last step
to the next on the wall clock. The timer counts on its own thread, at 14 ms multiples of its start on the performance
counter (a high-resolution waitable timer, src/sdl3/sdl3_time.c), so its counts come evenly, a minimised window's too.
It stamps each count (`tb_CountQpc`); the last step was due the counts not yet taken (`netrec_Owed`: `tb_Pending` and
the paced carry) and those taken or dropped without a step (`tb_SinceStep`: a paused clock, a wait for a turn) before
the last stamp. Paced single player's ticks are its session's turns': the stamp is when the last turn's last tick was
due on the session's clock (`srv_SoloDue`), and the ticks not yet taken are those of the turns run.

Alpha never goes back within one step, so it holds at 1 while the clock stands. It is 1 unless the frame blends
(`netrec_Blends`: paced inside the turns, not a replay, a shown window or FPS=): an unpaced game, a replay and a hidden
window without FPS= draw every frame at its tick. `d3_DrawAlpha` is the drawing's alpha: `tb_Alpha`, or 1 with
`[Gfx] Interpolate=0`.

## The draw-only fields

- `D3OBJECT.drawPrev` (src/zig/drawprev.zig): an object's place, offset, angles and scene from before the step that
  last moved it, and that step (`stamp`), or the step it was placed in at once (`snap`).
- `D3MESH.drawWorld` and `drawPoint`: the world matrix and the place the last drawing drew a blended mesh with;
  `D3MESH.animPrev`: each surface's animation slots' phases from before the step, and the phase the last drawing drew.
- `D3PARTSYS.drawFrom`, `drawTick`, `drawSpan`: each particle's place before its system's last step, that step's
  `d3_Time` and the ticks it took.
- `drawLag` of `D3SKY`, `D3TRAIN` and `D3TSNOW`, and the water's (d3_fl.c `d3fl_WaterTick`, `d3fl_WaterLag`): how
  far the drawn time was behind the effect's `d3_Time` stamp at its last frame.

The setters, the steps and the drawing write them; the simulation reads none of them.

## Objects

`sv_SimTick` brackets each step (`d3draw_BeginStep`, `d3draw_EndStep`). The first write of an object's place, offset,
angles or scene in a step (the setters `d3_SetObjectPos`, `d3_SetObject078`, `d3_SetObjectRot`, a scene move,
`d3_DrawCapture` before a direct write) copies the values before it and the step. A write outside a step, the object's
creation (`d3_InitObject`, a clone's too) and its showing (`d3if_Show`) place it at once, and later writes in that
step take nothing.

A mesh drawn while alpha is below 1 whose chain (the mesh and its parents) holds an object the last step moved is
drawn between its two tick states (d3_engine.c `d3_DrawObjectCB`, src/zig/drawblend.zig). Such an object's place
and offset go alpha of the way from `drawPrev`, its angles the shorter way round; the world matrix is composed through
the parents as `d3_MatToWorld` does, each blended or at its tick, into `drawWorld`, and `cameraMatrix` is made from
it. A mesh drawn so is made anew every frame, and once more at its tick when it stops. `worldMatrix`, `pos`, `matrix`,
the level of detail and the surface stay the tick's. Between two drawings `cameraMatrix` is the last drawing's until
the object's next write.

An object is drawn at its tick (it snaps) when:
- its stamp is not the last step's;
- it was placed at once in that step;
- its scene changed;
- its place moved more than `max_move` (16 units) along the ground in the step. Walkers, animals and carts go at
  most 4.5 units a step, the builders 6.2; a climb onto a raised floor, which eases up by a quarter of the height a
  step, is drawn along its way.

The shadows take the drawn world (d3s.c through `d3_DrawnWorld` and `d3_DrawnPoint`), and a blended frame projects
a blended object's shadow anew; the mirror reflects the drawn worlds too (d3_mir.c). The screen's readers (picking
`d3_GetBounds`, the screen boxes of d3_interface.c, the band selection of sv.c) take `cameraMatrix` as the last
drawing drew it (`d3_DrawnMatrix`): a click hits what is shown.

## Animation phases

A vertex animation (a walk, a gesture) is drawn between its ticks too. Each step saves every slot's phase before it
(`animPrev`: the animation, the key frames, the sub-frame and its fraction; d3_anim.c `d3anim_TickObject`), and a
frame below 1 draws the phase alpha of the way from it to the tick's, within the key frame segment or on into the next
(`d3anim_DrawPhase`, from `d3anim_WriteVerts`). Another animation, another direction, a segment further on or a phase
that goes back (a loop's restart, a new start) is drawn at the tick. The slots themselves, which the simulation reads
(an animation's end, the root motion), stay the tick's.

## The camera

The camera is each machine's own and moves by the frame's time, not by the ticks: its flight (the shown camera's path,
`d3_StepCamera` from sv_RunFrame, not while `tb_Paused`; every other object's path steps per tick), the scroll's speed
(`sv_ScrollCamera`) and the height's easing (`sv_EaseCameraHeight`, a fifteenth of the way per tick of time). The
frame's time is on the wall clock where the ticks follow it (paced, not a replay: `netrec_WallClock`), else the ticks
taken, at most `TB_CAMERA_TICKS` (tb.c `tb_FrameClock`, `tb_ClockTicks`). A flight's place takes the fraction of its
time too, so a frame between two ticks moves it, and a scroll goes as far in a second at 60 frames as at 144. The
culling, the level of detail, the sounds, the picking and the player's camera record (saved, not hashed) follow it and
are presentation. A cutscene's camera moves the same way: its scripts' flights (CameraFlight, d3t_MoveCameraPath) are
the shown camera's path, and their cuts (SetCameraToDummy), written in a step, are drawn at once. The pointer at a
screen border scrolls the camera except in a game started MINIMIZED (netsim's, netreplay's) or under CAMTEST, whose
hidden window's pointer may stand at a border.

## Effects

The drawn time is `d3_DrawTime()`, `d3_Time - 1 + d3_DrawAlpha()`: the time the objects are drawn at, `d3_Time` itself
in a frame drawn at its tick. An effect that steps by the time keeps the original's `d3_Time` stamp of its last frame,
which its creation and its commands set too, and the drawn time's lag behind it then (`d3_DrawLag`); `d3_DrawTicks`
gives the drawn ticks since, whole ticks as the original's difference of `d3_Time`, so a frame at its tick steps it as
the original did.

By the drawn time, in every frame:
- **Rain and snow** (d3_tools.c `d3t_DrawRain`, `d3t_DrawSnow`): the drops and flakes fall by the drawn ticks. The
  ramps of their count and wind stay on `d3_Time`: whole drops, eased over a second.
- **The water** (d3_fl.c `d3fl_UpdateWater`): the waves and the texture offsets.
- **The sky** (d3_sky.c `d3sky_Draw`): the layers' fades and drift.
- **The sun rays** (d3_tools.c `d3t_UpdateSunRays`): the fade in and out, and the turn towards the sun, 0.0002
  rad a drawn tick (the original's per frame turned the faster the more frames).
- **Particles** (d3_par.c): each system's callback runs in every drawn frame and moves its particles by
  `d3_Time`, a tick at a time; their lifetimes and the system's end follow `d3_Time`. A frame draws a particle back
  from its tick place by `1 - alpha` of its last step's move per tick (`par_Drawn`, from `drawFrom`). A particle born
  in the step (dead before it), a move longer than 50 units or more than `TB_FRAME_TICKS` ticks, and the blood's two
  systems (`d3t_BloodCB`, `ocmd_ParticleCB`), which move their particles at every call, are drawn at
  their place. A system's own transform is its tick's.

On the ticks:
- the texture animations' frames (`tex_Animate`, the water's texture): whole frames, a flip at most a tick off;
- the texture scroll tables (`ts_UpdateScroll`), which the Direct3D 8 renderer does not read;
- the lights' flicker (d3_light.c `d3_LightFlicker`), a step per tick between random targets;
- the screen fades and the 2D animations, whose ends the game waits for. A fade ends as it is drawn; of the 32 at a
  time, a new one with the table full takes the oldest slot of a fade removed when it ends (one a view not drawn
  kept), else it is done at once and not drawn (d2.c `d2_StartFade`).

## The switches

- `[Gfx] Interpolate=0` in game.INI (`d3_Interpolate`): draws every object, animation and effect at its tick; the
  camera still moves by the frame's time.
- FPS=<hz>, a test's (netsim `--fps K=HZ`): inside the turns, paced, a frame waits for the next of hz slots a second on
  the wall clock (netrec.c `netrec_AwaitTick`), whether or not the window counts as shown, so that netsim's minimised
  window draws as a shown one on a display of hz. A frame that waits for a turn waits for its slot too; a message that
  comes meanwhile ends the wait at once, runs, and the frame is drawn in its slot (`netrec_AwaitDraw`). A window that
  comes to count as shown is traced ("netrec: the window is shown"), and netsim reports it: its present need not wait
  for the display, and without FPS= nothing else holds its frames.
- DRAWLOG=<n>, a test's: each game logs, for every frame that draws the town or a cutscene's scene, to
  drawlog-<pid>.log: the wall time, the steps so far, alpha, the 3D drawing's time (`d3_RenderUs`), the camera's place
  and what moves it (`sv_DrawLogCamera`: a flight, the last step, the scroll, the height's easing), and in the town the
  water's first wave phase and the first particle drawn between two ticks with its tick and drawn places
  (`d3_DrawLogEffects`), and the tick and drawn places of the first n shown walkers, their first n carts and the first n
  animals (ch.c `ch_DrawLog`; with the place a shown shadow was projected for, `d3_DrawnShadow`, and a walker's main
  animation phase at the tick and as drawn, `d3_DrawnAnim`).
- CAMTEST, a test's: the town's camera moves by itself on the wall clock, a scroll each way and a flight there and back
  in a loop (sv.c `sv_CamTest`), with a cannon ball's smoke and earth below it at each pause.

## Checking the drawing

A run at a display's frame rate: `zig build netsim -- --timescale 1 --minutes 30 --fps 0=144 DRAWLOG=8`, CAMTEST for
the camera and the particles. netsim checks each game's log (tools/drawlog_check.zig) and reports per kind:
- the share of a moving object's frames in which its drawn place changes, and how evenly its drawn progress keeps up
  with the wall clock (the coefficient of variation of its rate: near 0 when blended, about 1 at the ticks);
- failures: a drawn place that goes back along the object's way within a step or leaves the segment between its last
  two tick places, a jump not drawn at its tick place at once, a shadow projected for another place than the drawn
  one, and a walker's drawn animation phase that goes back within a step;
- the camera, by what moves it (a cutscene's too): the share of its frames that move it, its speed, the median distance
  and time of a scroll or a flight, and how evenly it moves from frame to frame;
- the effects: the share of the frames that change the water's phase and a particle's drawn place, beside the share
  that changes its tick place.

At 144 frames a second nearly every frame changes a moving object's place, the water and a particle; with
`Interpolate=0` about half do. The recordings of such a run replay with the same logs (`zig build netreplay`).
