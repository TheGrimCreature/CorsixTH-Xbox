# CorsixTH on original Xbox - ToxiCity Free Build 15d

## Build 15d hardware result

**Passed on an original Xbox.** During a ten-minute session with 52 patients,
three doctors and one nurse, the tester observed no drop in frame rate or
loss of stability.

Patients still clip through objects and walls, especially along exterior
room walls. The host walking tests did not catch this. Include patient
movement along the corridor side of room walls in future render tests.
Keep the current width and height picker for now and revisit resizing later.

## Build 15d automatic audio startup

After rebuilding, replace **both** `default.xbe` and `OFFICE.BIN` from `build/update15d` when updating from 15c.

1. Boot at low volume. The title screen should be quiet with no audio prompt.
   Press Back to check that the game exits cleanly.
2. Relaunch and press X to enter ToxiCity. Check menu clicks, room placement,
   and door sounds without enabling audio manually.
3. Return to the title and press Back to exit again.

Build 15c passed the manual audio startup and exit checks on an original
Xbox. Audio remained stable for five minutes with two GP's offices, a
Pharmacy and an Inflator Room.

The NXDK AC97 driver locks two descriptor lists in memory and supplies
their physical base addresses to the controller. In 15 through 15b the
PCM list crossed a page boundary. The build now compiles the installed
HAL audio source with a page-aligned device and checks the linker map.
This does not change the installed SDK.

## Build 15 hardware check

From 14b copy all four files in `build/update15` into the existing game
folder. Use `build/disc` for a clean install. Previous sections below
describe the controls for older builds.

1. Enter ToxiCity with X. Check the toolbar at 720�480 NTSC. From left
   to right the money icon opens hospital management, the calendar shows
   the date, and the four blue buttons open rooms, corridor objects,
   wall visibility and reception. Hover with the syringe to see each action.
2. In layout, Black opens management and X opens the room list.
   Pick a type, change width with D-pad left/right and height with up/down.
   Each side ranges from 4 to 8 tiles (6 to 8 for the Ward). Press A to
   position, X to resize, A to build or B to cancel. Try 4 by 8 and 8 by 4.
   Check that the footprint is opaque light blue on clear floor, red on
   blocked tiles and red throughout if no door or safe route is possible.
   Check that placing or cancelling clears the blueprint. White opens
   the object picker for the tile under the syringe. Use D-pad up/down or
   the right stick to highlight a row. A selects, B backs out.
3. Point inside a GP office and press White. Check that the walls remain
   solid. Select a required object, use X to rotate and A to place. The
   picker returns after placement. Black reopens it while furnishing.
   White removes a placed item in edit mode. Install one doctor, then
   B to leave the office. Y toggles transparency during furniture
   placement and layout. On-duty GP test controls retain Y for patient placement.
4. In each empty treatment room press White. Choose the cabinet or
   Inflator and place it on an interior tile with clear approach space.
   Equipment uses the north orientation. Pick the Nurse for the Pharmacy
   or Doctor for the Inflator Room separately. Try both placement orders
   and check that incomplete rooms do not accept referrals. Select the
   staff entry again and press White to unstaff an idle room.
   Reopen the picker to add a plant or radiator. Position radiators along
   a wall, away from doors. Ward functionality remains limited to a shell
   and optional decorations.
5. Press White over corridor floor to pick a reception desk, bench,
   drinks machine, plant or radiator. Rotate drinks machines and radiators
   with X. Desks and benches retain Y for rotation. White removes unused
   objects while placing that object category. Press B to finish.
6. At reception press A again on the desk to assign staff. Open the
   hospital from Black to admit random patients. Closing stops new
   automatic arrivals. Manual additions still work. Verify treatment
   queues and departures, then watch the average needs indicators.
7. To test thirst quickly, leave the GP unstaffed. Put a machine within
   eight steps of the front of reception with clear space on its serving
   side. Add patients, return to layout, press Start and select 10x needs
   speed. Resume. Allow about a minute. Watch the lead patient leave
   the line, hear the coin and can sounds, and check they return ahead
   of the next patient. Repeat with a patient waiting for treatment.
   The speed setting advances needs and dates only. Restore 1x after testing.
8. Check the warmth trend near a radiator, the syringe hotspot, scrolling
   smoothness and repeated use of the menus. Report missing or clipped
   objects with their orientation. Confirm changing transparency does
   not alter doors or routing.

### Additional Build 15d checks

- Compare each solid object preview with its final position after pressing A.
  Rotate objects and try the Pharmacy cabinet against its back wall.
- Watch patients and staff pass the four walls, doors and windows of each
  working room. Check the Inflator doctor's return around the machine.
- Face GP desks and patient chairs in all four directions. Check the
  speaking and nodding exchange for both doctors and all patient types.
  The CD supplies static rear poses for some directions. The packer adds
  a small head dip to those poses.
- Listen for volume changes during overlapping door, typing and treatment
  sounds. Check that the end of a quiet sample does not change another
  sound's volume.

### Build 15 implementation scope

The Xbox picker follows `dialogs/edit_room.lua` and
`dialogs/furnish_corridor.lua` for required and optional items. It uses
retail object thumbnails, FONT01V and the PANEL02V pieces identified in
`dialogs/bottom_panel.lua`. The layout and toolbar actions are adapted
for the controller and TV margins. There is no economy charge in Free Build.

Patient updates follow the daily rules in `entities/humanoid.lua` and
`entities/humanoids/patient.lua`. Heat uses the weighted-neighbour
approach in `th_map.cpp` with seasonal temperatures from `world.lua`.
A healthy plant adds a small happiness bonus within two tiles. Plant
deterioration, maintenance and working toilets are deferred. Drinks are
available to the head of each reception line and waiting treatment
referrals. Each machine serves one patient at a time. The port reserves
the return path to keep the queue position. See `build/picker15.bmp`
and `build/drink15-0.bmp` through `build/drink15-3.bmp` for host renders.

## Build 14b hardware check

Build 14b passed the original Xbox hardware test.

From Build 14a replace only `default.xbe` from `build/update14b`.
From Build 14 use the regenerated two-file `build/update14a` folder.
Older instructions below record earlier behavior.

1. Place adjacent GP, Pharmacy and Inflator rooms with doors facing
   different directions. Watch the walls during referrals, entry,
   treatment and exit, including while the reception editor is open.
   Only the foreground of the office being furnished should fade.
2. Put a Pharmacy far from the hospital entrance. Send several Cold or
   Piles patients through two GPs. Watch a bench and the Pharmacy door.
   The next patient can approach while the previous patient walks home.
   The staff member and door must be available before the next treatment.
3. Repeat with Bloaty Head and check the doctor returns to position.
   With two clinics staffed, look for overlapping visits. Stop arrivals
   and check that the Cured and Left counters converge.

### Source behavior checked

In CorsixTH Lua, `room.lua` sets the default maximum to one patient.
Neither `rooms/pharmacy.lua` nor `rooms/inflation.lua` overrides it.
Their multi-use callbacks finish treatment through `dealtWithPatient`.
`humanoid_actions/walk.lua` notifies the room after crossing the door.
`Room:onHumanoidLeave` removes the occupant and tries to advance the
door queue, subject to door and staff availability. `queue.lua` prioritizes
departures. `humanoid_actions/queue.lua` manages waiting positions.
`game_ui.lua` controls wall transparency separately from treatment.

The Xbox port uses fixed waiting slots and independent departure paths.
The host suite compares 24 idle and reserved door views and checks that a
second Pharmacy referral starts before the previous patient reaches the exit.

## Build 14a hardware check

From Build 14 copy both files from `build/update14a`. From 13a use
the regenerated 11-file `build/update14` folder. Clean installs use `build/disc`.

1. Place adjoining GP and Inflator rooms in both orders. Check that the
   visible interior stays white on the GP side and blue on the Inflator side.
2. Press Black and choose Benches. Use Y to rotate, A to place, White
   to remove an unused bench and B to finish. Leave the approach clear.
3. Leave one clinic unequipped. Send a matching patient through reception.
   Check that the GP resumes work and the patient finds a reachable bench.
   Try removing an occupied bench. It should stay in place. Without a free
   seat the patient can wait standing. Add a bench while they wait.
4. Press Y over the missing clinic to equip and staff it. Watch the
   patient get up, walk to treatment and leave the hospital.
5. Observe the nurse and Inflator doctor between visits. Both should
   walk and pause inside their rooms. A patient may briefly wait outside
   while staff return to the equipment. Check that treatment starts.
6. Enable automatic arrivals and check the queue drains after switching
   them off. Up to 20 referrals can wait independently. With no free
   waiting slot or reachable waiting spot, a patient can still wait at
   the GP door. The doctor should keep moving.

## Build 14 hardware check

From Build 13a copy **all 11 files** from `build/update14` into your existing
game folder. A clean install uses `build/disc`. Earlier sections describe
historical builds and their controls.

1. Press X at the title. Pan with the left stick or D-pad. Move the retail
   syringe with the right stick and check that the tip selects the intended
   tile. Start resets the view and pointer.
2. Press Black in layout mode. Use the syringe or D-pad to highlight a
   menu button. A selects and B closes. To edit a room, point at it before
   opening the menu and choose Doors and windows. White still removes.
3. Build and staff a GP's Office as in Build 13. Leave furnishing with B.
   Build a Pharmacy and an Inflator Room with clear door approaches. Press
   Y over each to equip it and assign the required staff. Check white tiles
   in the Pharmacy and blue walls and window surrounds in the Inflator Room.
4. Click the left stick, place a reception desk with A and press A again
   to staff it. Leave space for the line. Press B to return to layout.
5. In the Black menu enable Auto arrivals. It starts off. Every eight
   seconds the game attempts an arrival at a staffed desk with a free
   approach. Each roll is independent of Manual and may repeat. Turn
   arrivals off to let the queue drain.
6. Follow a patient from outside to reception, through check-in, a GP visit,
   treatment and out through an entrance. Check that typing stops during
   the seated exchange. Face the chair east or south to see the mouth.
   The GP may resume typing after the patient stands.
7. To force a case, cycle Manual with A, then add a patient with A at
   a staffed reception desk. Wait for that arrival to join the line
   before adding another at the same desk. GP only retains the old queue
   test. Direct admission inside the GP editor also remains a consultation
   test. Use reception for the full route.
8. For Uncommon Cold and Heaped Piles listen for the cabinet, tap, pour
   and swallow. For Bloaty Head verify a male patient with an enlarged head
   until the pop, then a normal head after reinflation. Listen for the pop
   and pump. Check repeated use and animation speed.
9. Dx, Cured and Left count completed diagnoses, cures and departures.
   The second line shows the latest diagnosis and the number awaiting
   Pharmacy (Rx) or Inflator referral. In the original Build 14 a missing or occupied clinic held
   the referral at the GP door and reserved that GP. Build and staff the
   missing clinic to continue. In Build 14 a clinic stayed reserved until its patient
   reached the exit. Check that the counters converge after arrivals stop.

The host run checks 120 randomized arrivals with cancellation, three
specific cases and 12 additional automatic visits. Inspect `build/menu14.bmp`,
`build/arrival14.bmp` and `build/clinic1.bmp` through `build/clinic3.bmp`.
Hardware timing, audio sync and memory stability still need verification.

## Build 13a filing cabinet rendering

The original Xbox retest confirmed that the filing cabinet no longer clips
through the wall during use.

From Build 13 replace only `default.xbe` using `build/update13a`.
Check the west-facing cabinet as the doctor opens and closes it, with
the near walls visible. Cabinet use still runs at 10 FPS.

The host test compares opaque foreground wall pixels across 2,784 frames
in a 4×4 office. It covers both doctors, all perimeter tiles, usable
orientations, two door positions, and walls with and without windows.
The failing frame count fell from 480 to zero after correcting draw order.
See `build/cab-full.bmp` and `build/cab-cut.bmp` for closed/open pairs.
Rows run north, east, south and west from top to bottom.

## Build 13 hardware results

The tester confirmed that 20 patients queued in order, advanced naturally
and distributed themselves between available doctors. A filing cabinet
clipped through the wall during use, prompting the Build 13a render test.

## Build 13 reception

From Build 12a copy both `default.xbe` and `OFFICE.BIN` from
`build/update13` into the game folder. For a clean install use
`build/disc`. The animation bank now contains reception sprites.

1. Build and furnish a GP's Office with a doctor. Press B to leave
   furnishing so reception can refer patients to it.
2. In the Free Build layout click the left stick (L3). Pan to open
   corridor floor, leaving space for the line. Y rotates the preview.
   Green marks the patient side, white the staff side and gold the desk.
   Red means blocked. A places the desk.
3. With the desk selected press A again to assign a receptionist. Watch
   the receptionist walk in from the white side. X switches patient
   type and A adds one patient at the back of the line.
4. Add three patients, alternating types. The front patient checks in
   for about 2.9 seconds before routing to the nearest available GP.
   The line advances in arrival order. If no office is reachable the
   patient waits and reception retries. Check that VISITS increases
   after a patient finishes the consultation and leaves the room.
5. Try a second staffed GP's Office. Both offices can receive referrals
   concurrently. A reserved office becomes editable once its visit ends.
6. White removes the last waiting patient. With the queue empty White
   unassigns the receptionist, then removes the empty desk. B returns
   to the layout. Reception continues working while you build.

This build allows up to eight desks and 20 waiting patients per desk
where space permits. Each receptionist has skill 0.5. Patients are
added manually. WAITING and VISITS count reception patients across
all desks. The earlier direct GP admission controls remain available
in a free office. Patients leave the simulation at the office exit.

## Build 12a hardware results

Scrolling was smooth on an original Xbox with both the left analog stick
and the D-pad. The tester built 27 pharmacies and two GP's Offices for a
total of 29 rooms and observed no noticeable change in animation speed.
This was a visual check. No frame rate measurements were recorded.

## Build 12a map scrolling

From Build 12 replace only `default.xbe` using `build/update12a`.
Pan the layout with the left stick or D-pad. The stick controls speed,
and the D-pad uses a constant speed. The white marker shows the tile
selected for construction. Wall editing, furniture and patient placement
retain precise selection. Start finds a nearby build site.

Check horizontal, vertical and diagonal movement, including short taps
and release. Return from an office or wall editor and check that the
camera returns to the same spot. Try scrolling across a crowded layout.

## Build 12 hardware results

On an original Xbox the tester confirmed walking, door transitions, chair
alignment, audio synchronization and consecutive consultations. A layout
with 19 rooms covering most usable interior space showed no noticeable
slowdown in animation or scrolling. This was a visual check before the
Build 12a camera change.

## Build 12 GP consultations

From Build 11d copy all four files from `build/update12` into your game
folder. Replace `default.xbe` and `OFFICE.BIN` together and add `SIT.WAV`
and `GETUP.WAV`. For a clean installation copy the full `build/disc` folder.

1. From the title press X, build a GP's Office with A, then press Y.
   Place a desk, filing cabinet, patient chair and one doctor.
2. When the GP starts work, X switches between male and female patients.
   A admits the patient at the door of the selected office.
3. Alternatively press Y, move with the D-pad or stick and press A on a
   green corridor tile. Red marks an invalid spot or a route that would
   leave the current view.
4. The patient waits until the doctor is at the desk, enters, walks to the
   chair and sits down. Check the door sounds, sit and stand cues and the
   doctor's typing. The doctor stays seated to keep the aisle clear.
5. Watch the patient exit and the visit count increase. A patient placed
   in a corridor walks back to the starting tile. Repeat with the other
   patient. B cancels an active visit. When idle B leaves the office.
6. Try a rotated chair and a different door position. Check that the GP
   resumes the cabinet routine and Start allows editing between visits.

Direct admission handles one selected visit at a time. The GP uses the CorsixTH
skill formula with skill 0.5 and up to three extra desk cycles. The visit
count covers all offices for the session. Disease
simulation, payments and referrals are pending.

## Build 11d hardware results

The tester confirmed on an original Xbox that typing sounds follow the
doctor's hand movements and that the cabinet animation speed is correct.
Walking, desk and door animations run at 15 FPS. The cabinet uses 10 FPS.

## Build 11 GP's Office

Press X at the title and A to build the initial room. Select the office
and press Y to furnish it. The near walls are hidden while furnishing.

* Move with the D-pad or left stick. X cycles desk, filing cabinet,
  patient chair, plant, Doctor 1 and Doctor 2. A places the selection.
* Y turns a preview on empty floor or rotates the furniture under the
  cursor to its next valid orientation. White removes the highlighted item.
* One desk, cabinet, chair and doctor start the GP routine automatically.
  The plant is optional. Each office allows one of each item and one doctor.
* B returns to the layout while the GP continues working. Press Y on
  the office and Start to edit. The doctor returns to the placement tile.
  White there removes the doctor so the other variant can be placed.
  Start or B resumes work when the office is complete.

The routine adapts GPRoom:doStaffUseCycle for two non-consultant appearances
with skill 0.5. Each doctor walks between the cabinet and desk with five
to thirteen desk loops per visit. The chair reserves patient access.
Hiring, other optional furnishings and saving are pending.
The door visitor remains a separate animation check.

## Rooms, doors and windows (Build 10)

1. Press X at the title to enter Free Build. A or Start opens the viewer.
2. Press A on the initial green GP office plan to build the shell.
3. Press A again with the room selected. A test patient should enter and
   exit. Listen for an opening and closing sound in each direction.
4. Press Black on the room. Cycle through non-corner wall positions with
   the D-pad. Press X to add or remove a window. A moves the single door
   to a clear segment. B finishes editing. Press A to test the new door.
5. Try placing a room flush with a hospital wall. Structural walls stay
   intact. A blocked move should leave the previous door usable.
6. Press White after the visit to remove the room. B returns to the title.
   Press A to check the original ToxiCity layout.

Pan with the D-pad or left stick. Start finds a
nearby valid site. X cycles GP office, pharmacy and ward. Y cycles three
square sizes per type. Green allows building, red means blocked, and gold
selects a room. Placement protects door approaches and corridor connectivity.
Layouts stay in memory until the executable exits. The calendar and
viewer walkers pause in the editor.

CorsixTH config_finder.lua and app.lua restrict Free Build to standalone
custom levels. The Xbox editor uses level 1's layout separately from the
campaign. It loads the supplied reputation.lua and endconditions.lua with
a minimal Lua adapter, creates free-build goals and charges no money.
The port does not yet implement furnishing outside GP offices, full hospital management,
automatic arrivals, disk saves, announcements or music.

The packer builds DOORS.BIN from retail animations 104, 182 and 184.
The door test reserves the threshold for 39 frames at 15 FPS. Sound
entries 17 and 18 from SOUND-0.DAT play at the retail animation cues.
Build 10a mixes opening and closing independently so both clips finish
at their original speed even when they overlap during the exit.
If audio hardware initialization fails the application continues silently.

## Build 08 hardware results

The tester reported correct walking, wall clipping and smooth scrolling on
the original Xbox. FREE stayed at 53,940 KiB. Direct output ran at 60â€“63 FPS
with characters enabled or disabled.

The viewer displays the retail title and 12 campaign maps. Two patients,
a doctor, a nurse and a handyman walk short routes, pause and turn around.
The viewer uses its own tile search and timer.

## Test the characters

1. Enter map 1 and check the five walkers. White toggles people. Y toggles
   walls. The calendar overlay can hide part of the scene. Click the right
   stick twice from the calendar to hide it.
2. Pan diagonally past moving characters. Watch for trails or missing limbs.
   On map 3 pan up and right toward the building across the road. Check that
   feet and shadows disappear behind the foreground brickwork.
3. Compare D FPS with White on and off while scrolling. Check FREE after
   several map switches. Press Start to return to the initial camera.

The build runs pack_people.cpp with UCRT64 g++. It reads VSPR-0.DAT/TAB,
VSTART-1, VFRA-1, VLIST-1 and VELE-1 from game_files/DATA. The generated
PEOPLE.BIN holds 70 indexed frames (350 KiB). Keep it local with the CD
assets. NPCs follow separate routes found by breadth-first search on
passable hospital tiles. They can be outside the initial view on some maps.
Their walking speed is independent of the accelerated calendar.

## Test the calendar

Enter a map with A or Start. The clock starts in year 1, month 1, day 1.
It uses CorsixTH's 50 hours per day. The test runs at 10 game hours per
second. Hold the right trigger for 10Ã— speed. From the start, February
should arrive after 15.5 seconds at full speed. B pauses at the title,
A resumes, and switching maps resets the clock. Start only recentres.

The top rows show year, month, day and hour. The other rows are in KiB.
LUA is the current Lua heap, PRE and POST are available physical memory
immediately before and after Lua startup, and FREE is available memory
on the latest clock update. PRE and POST are taken before the viewport
cache is created. Host runs show zero for console statistics.
Note all four readings on entry and after several map changes. The heap
can grow and shrink as Lua collects garbage.

## Scrolling comparison

Cached rendering stores the static view in one additional
640 Ã— 480 surface (about 1.17 MiB at 32 bits per pixel).

On a map, click the right stick to cycle calendar, profiler, and hidden. Click
the left stick to switch between cached and full redraw (amber F).
While on a map, Back selects cached rendering and switches between direct
output (green D, default) and the SDL window path (green C). On the title
screen Back still exits. The counter measures rendered frames.
With people enabled the viewer keeps rendering even at rest. Allow half a second
of continuous scrolling after each switch for a fresh reading.

Start at the entrance on map 1. Hold the D-pad right for two seconds with
walls visible. Note the reading, press Start to recenter, press Back and
repeat. Repeat both runs with Y toggled. Look for stale edges on diagonal
movement and after map changes. B returns to the title and Back exits.

## Test 04 profiler

D streams the circular cache directly into the NXDK framebuffer. COPY is
zero by design and SHOW includes the transfer and flush. Check for tearing,
incorrect colours and stale strips when scrolling diagonally. Compare
scroll speed between D and C. The frame pacing delay is part of OTHER.

Click the right stick for the panel. Hold the D-pad for at least two
seconds and record all six rows for each of the four comparisons above.
Readings are averages over roughly half a second of consecutive rendered
frames. They reset on button presses and hold when the map is idle.

| Row | Measurement |
| --- | --- |
| D / C / F FPS | Direct cached / SDL cached / full redraw frames per second |
| DRAW | Scenery rendering, including cache maintenance |
| COPY | Cache to window surface, zero for full redraw |
| SHOW | Direct transfer or SDL window update |
| OTHER | Input, overlay, pacing delay and remaining loop work |
| TOTAL | Mean elapsed time per rendered frame |

Times are in milliseconds, rounded independently. SHOW measures the
elapsed transfer time including any blocking. It
does not measure the TV's scanout. The host profile.bmp uses synthetic data.

The D-pad moves 276 pixels per second on each active axis. Full stick
deflection gives 414 pixels per second per axis. A two-second horizontal
D-pad run should cover about 552 pixels in either renderer away from edges.
Subpixel movement carries between frames. A stall over 100 ms contributes
at most 100 ms of movement to avoid jumping.

## Test 07 automated memory comparison

Enter any map, hold the left trigger and press Start. Release both.
When DONE appears, photograph the table. B stops the run or returns to the
previous map with its camera and calendar reset. No log files are written.

Normal switching now uses 41,900 bytes of compressed maps in the existing
startup buffer. The test runs five blocks of 120 switches each, starting
and ending on map 1. RAM 1 and 2 use preloaded maps, DISK1 and 2 repeat
the file reads from build 06, and RAM 3 checks for continued growth.
Each step decompresses, resets the Lua clock and redraws offscreen. Only
the progress screen is presented. Each checkpoint follows a Lua collection.
The table reports available physical memory, kernel pool, system cache,
committed virtual memory and Lua heap in KiB. The columns overlap and
should not be added together. Host tests show zero for Xbox counters.

### Original Xbox result

The photographed run completed 600 switches. All six checkpoints showed
54,420 KiB FREE, 64 KiB CACHE and 25 KiB LUA. No retained growth was
visible across 360 RAM and 240 disk switches. This weakens the earlier
file-loading hypothesis. The run resets the calendar, collects Lua garbage
before sampling and renders maps offscreen. It does not reproduce the
normal button events, live clock updates or per-map display transfers.
The earlier manual drops remain unexplained. A follow-up hardware test of
60 rapid manual switches and 30 seconds idle held at 54,420 KiB FREE.

## Test 06 map loading

Build 05 subsequently showed repeated 4 KiB FREE drops around maps 3â€“4
after wrapping. In this NXDK checkout, threaded PDCLib opens a kernel
mutex per stream but fclose does not call mtx_destroy. Build 06 uses
CreateFileA, ReadFile and CloseHandle for map, graphics and script loads.
The SDK itself is unchanged. Windows process handles stayed at 121 across
1,200 map changes with calendar resets and redraws. On hardware, FREE
stayed at 54,380 KiB for five minutes idle and two minutes accelerated.
LUA ranged from 26 to 51 KiB during acceleration. Slow, fast and rapid
switching saw successive FREE readings of 54,376, 54,372 and 54,368 KiB
on maps 2, 12 and 10. The cause and long-term trend remain unconfirmed.

## Test 05 hardware results

The original Xbox booted the Lua build. The calendar advanced normally
and crossed several months with the right trigger held. Direct rendering
ran at 60â€“61 FPS with the calendar running.

| Measurement | KiB |
| --- | ---: |
| Peak observed Lua heap | 51 |
| Available before Lua startup (PRE) | 55,752 |
| Available after Lua startup (POST) | 55,752 |
| FREE on the map | 54,416 |
| FREE after several map changes | 54,412 |

PRE and POST are one-time snapshots. Available memory is measured in
4 KiB pages, while LUA tracks allocations inside the VM. The one-page
change after switching maps does not establish a leak. Compare repeated
cycles ending on the same map when testing future builds.

## Test 04 hardware results

User-reported peak readings on the original Xbox. All times are in ms.

| Mode | Scenery | FPS | DRAW | COPY | SHOW | OTHER | TOTAL |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| D | On | 62 | 0.7 | 0.0 | 5.7 | 9.8 | 16.2 |
| D | Off | 62 | 0.7 | 0.0 | 5.8 | 9.7 | 16.2 |

The tester reported no graphical issues or noticeable change in scrolling
smoothness. Keep direct output as the default. The loop waits toward a
16 ms minimum frame time before recording TOTAL. OTHER includes that wait,
input and profiling. The exact wait time was not measured separately.
These readings cover static maps only and measure loop rate, not TV refresh.

## Test 03 hardware results

User-reported readings at peak FPS, in milliseconds except FPS.

| Mode | Scenery | FPS | DRAW | COPY | SHOW | OTHER | TOTAL |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| C | On | 34 | 1.0 | 8.2 | 19.2 | 0.6 | 29.1 |
| C | Off | 34 | 0.9 | 8.7 | 19.3 | 0.7 | 29.6 |
| F | On | 26 | 18.8 | 0.0 | 19.3 | 0.6 | 38.7 |
| F | Off | 28 | 15.4 | 0.0 | 19.3 | 0.7 | 35.3 |

## Test 02 hardware results

Measured on the original Xbox while scrolling. Y controls the wall and
scenery layer. Animated entities and hospital simulation are still absent.

| Rendering mode | Scenery on | Scenery off |
| --- | --- | --- |
| Cached (default) | 34â€“35 FPS | 34â€“35 FPS |
| Full redraw | 24â€“25 FPS | 28â€“29 FPS |

Caching removed the measured scenery penalty. At 34â€“35 FPS a frame takes
about 29 ms. Test 02 measured camera motion in pixels per frame, so faster
rendering also sped up scrolling.

## Test 01 hardware results

The tester reported 720 Ã— 480 NTSC output. The application requests a
640 Ã— 480 framebuffer. Loading, colours and framing passed. Map 1 matched
the host image. Movement, stick release, recentering, wall visibility,
map navigation and wrapping, B and Back worked. No flicker or floor gaps
were reported. Scrolling slowed with scenery enabled. No FPS measurement
was available for that run.

## Test on a softmodded Xbox

1. Transfer the entire contents of `build/disc` in binary mode into a new folder
   such as E:\Games\THMapTest on a partition with free space. Keep all files
   together. Leave the dashboard and system files alone.
2. Launch default.xbe with the dashboard file manager. Check for the title
   image, readable colours and any cropped edges. If a load fails, note the
   filename or message before the 15-second error screen closes.
3. Press A or Start. Compare the entrance with build/map1.bmp from the host
   test. Move using the left stick and D-pad. Check for drift when released,
   gaps in the floor, flicker, or jerky motion. Start recentres the camera.
4. Y toggles walls. A advances one map and X goes back one. Test wrapping
   between 12 and 1, then repeat a few cycles. Try unplugging and reconnecting
   the pad. B returns to the title. Back on the title exits the program.
5. Record the console video mode, last successful step and any error text.
   A phone photo of unexpected output is useful.

For xemu, load build/CorsixTH.iso and reset the emulated console. It requires a
working xemu setup with its own boot ROM, BIOS and virtual HDD. The ISO and
disc folder include retail assets. Keep them local.
