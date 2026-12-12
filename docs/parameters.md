# Parameters

"Assumed" means no source was found, or none was looked for, and the value is this project's choice.
Every assumed value that could plausibly change a verdict is varied in the robustness study.

| Parameter | Value | Where it comes from |
|---|---|---|
| Mass | 9.583788668 kg | [1] `world_inertia_mass`, free-flyer with four batteries |
| Inertia (x, y, z) | 0.153427995, 0.14271405, 0.162302759 kg m² | [1] `world_inertia_matrix`, products of inertia zero |
| Centre of mass | (3.71, -0.33, -2.53) mm | [1] `world_inertia_com` |
| Size | 12.5 in cube | [2] |
| Nozzles | 12; positions and directions in `core/alloc.c` | [3] `nozzle_offsets*`, `nozzle_orientations*` |
| Two fans, each feeding the six nozzles on its side | structure only | [4] section III-A |
| Largest push, forwards | 0.849 N | [5] table 1 |
| Thrust one fan can share among its nozzles | 0.4245 N | derived: half of 0.849 N, as a forward push uses one nozzle per fan |
| Largest push, sideways | 0.406 N | [5] table 1. Not used to set anything; checks the shared-fan model |
| Largest torque | 0.126 N m | [5] table 1. Not used; the model gives less (see below) |
| Thrust lag | 0.15 s | **assumed** |
| Air density | 1.2 kg/m³ | [3] `air_density` |
| Drag coefficient, area | 1.05, 0.092903 m² | [6] |
| Cabin airflow | 15 to 40 ft/min, random direction | [7] the range required in a station aisleway; uniform and steady is **assumed** |
| Cooling-fan push | 0.017 N, nose forwards | **assumed**. [4] says the air leaves at the aft end and the force is below 5 % of thrust; this is 2 % |
| Wall stiffness, damping, friction | 9455 N/m, 129.7 N s/m, 0.3 | **assumed**: about 0.1 s of contact, rebound ratio 0.55 |
| Room | 5.0 x 2.2 x 2.2 m | **assumed** |
| Position error | 0.0491 m RMS in 3-D | [4] table VIII, newest localizer |
| Pointing error | 0.0275 rad RMS | [4] table VIII |
| How those errors split | mostly a slow wander (10 s), the rest white | **assumed** |
| Speed and spin noise | 0.005 m/s, 0.002 rad/s per axis | **assumed** |
| Delay in readings | 0.2 s | **assumed**. [4] gives 0.18 s as the localizer's average run time, but the robot hides much of it by extrapolating with its inertial sensor |
| Control rate | 5 calls a second | this project's choice |
| Task: two points, 10 cm, 10 degrees, 3 cm/s, 5 degrees/s, held 5 s, 150 s limit, 0.1 m/s bump limit | | this project's own invention |

## Where the model disagrees with its sources

The force allocator treats each fan as a fixed budget of thrust shared among open nozzles. With the
mass centred it predicts 0.4245 N sideways against a published 0.406 N, but only 0.076 N m of torque about x
or z and 0.039 N m about y against a published 0.126 N m (`results/limits.csv`). The source does not
say which axis its figure is for. A real fan delivers more total thrust when more nozzles open, which
a fixed budget leaves out. The robustness study includes a run with the budget raised by half.

Source [4] gives 2.1 m/s as the robot's "normal operating maximum speed" in the same sentence that calls
0.5 m/s significantly higher. One of them must be a misprint, so neither is used.

## Sources

Opened on 12 December 2026.

1. NASA Astrobee robot software, `astrobee/config/worlds/iss.config`, commit bf43a42, Apache-2.0. <https://github.com/nasa/astrobee>
2. <https://www.nasa.gov/astrobee/>
3. As 1: `gnc/pmc/src/shared.cc` and `gnc/pmc/include/pmc/shared.h`.
4. Alexandrov et al., "Astrobee: Free-Flying Robots for the International Space Station", NTRS 20260001396.
   <https://ntrs.nasa.gov/citations/20260001396>
5. "Towards Open-Source and Modular Space Systems with ATMOS", arXiv 2501.16973, table 1, which itself collects
   the Astrobee figures from other papers. <https://arxiv.org/abs/2501.16973>
6. As 1: `description/description/urdf/model_drag.urdf.xacro`.
7. D. E. Williams, "International Space Station Temperature and Humidity Control Subsystem Verification for Node 1",
   NTRS 20070018272, page 3. <https://ntrs.nasa.gov/citations/20070018272>

Only numbers were taken from 1, 3 and 6. No code was copied, and the models built on those numbers are this
project's own.
