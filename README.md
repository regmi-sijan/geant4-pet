# PET ring in Geant4

[Geometry and physics guide (PDF, 6 pages)](docs/geant4-pet-geometry-physics-guide.pdf) — Follow a photon from the source through the detector and see how event 90 produced its recorded crystal pair.

[PET code walkthrough (PDF, 3 pages)](docs/geant4-pet-walkthrough.pdf) — Follow the Geant4 callbacks in a sequence diagram, then trace event 90 through all four CSV files.

![Transverse view of the 32-sector BGO PET detector with a central source and two oppositely directed photons](docs/pet-ring.svg)

The orange arrows show one possible emission direction in the plane of the ring.

![Longitudinal PET section with the ring axis horizontal and two example photon-pair directions](docs/pet-longitudinal.svg)

In this side view, the two teal strips are cuts through the same crystal ring. The solid arrows show a back-to-back pair aimed at the crystals. The dashed arrows show a separate pair escaping through the open ends.

![PET ring with blue chords for directly opposite crystal pairs and orange chords for the four off-diagonal pairs](docs/coincidences-ring.png)

The 1,000-event pilot (seed `12345`) recorded **209 coincidences**. Blue chords
represent 204 events in directly opposite crystals. Orange chords represent
the other 5 events: pair 6–23 fired twice, and pairs 11–26, 14–29, and 15–30
fired once each. Each chord connects the two crystals that reached 350 keV.

Each event represents an annihilation at rest at the center of an air-filled
ring. The source emits two 511 keV photons in opposite directions along a
random isotropic axis. Geant4 transports both photons and their secondary
particles. The 32 BGO crystal sectors cover a full circle, have an inner
radius of 20 cm, a radial thickness of 2 cm and an axial length of 16 cm.
Photons can escape through the open ends or deposit only part of their energy.

## Run in the cloud

Once these files are on the default branch, select **Actions > PET ring
example > Run workflow**. Download **pet-ring-results** from the completed run.
The pilot has 1,000 events and a fixed random seed.

## Read the results

The 1,000-event pilot (seed `12345`) had 647 events with zero fired crystals.
In 16 of them, crystals received energy but stayed below 350 keV. The other
631 events had no energy deposit in any crystal. Matching their event IDs to
the two primary photons' `entered_crystal` flags gave the following counts.

| Primary photons that entered a crystal | Events with zero deposited energy |
| --- | ---: |
| Neither photon (both missed the ring) | 616 |
| One photon | 0 |
| Both photons | 15 |

One CSV row represents one emitted pair. A crystal fires when its total
deposited energy reaches 350 keV. Exactly two fired crystals in the same
event give a coincidence. Their zero-based IDs identify the ends of an
approximate line of response. For a central source, examine whether their
IDs differ by 16 modulo 32. Divide the coincidence count by the number of
emitted pairs to estimate the coincidence efficiency for this geometry and cut.
An absent crystal has ID -1 and energy 0. Energies are in keV.

This teaching example uses event membership for coincidence matching. Its
scope excludes isotope decay, positron range, patient attenuation, optical
readout, electronic timing, accidental coincidences and image reconstruction.

## Code

![PET simulation workflow from ring geometry and photon generation through crystal scoring and CSV output](docs/pet-workflow.png)

Each event starts with two 511 keV photons emitted back to back from the center
of the ring. Geant4 tracks both photons and the secondary particles they produce.
To follow one event through the four files, look for the same `event_id` in each.

1. **First interaction** — `pet-events-first.csv` gives one row per original photon, with its first crystal and electromagnetic process. A crystal ID of `-1` means the photon had no such interaction in the ring. The unit vector (`dir_x`, `dir_y`, `dir_z`) gives its initial direction. The `entered_crystal` flag is 1 if the primary took a step inside any BGO crystal, including a crossing with zero energy deposit.
2. **Interaction history** — `pet-events-interactions.csv` records each electromagnetic interaction of an original photon inside a crystal. Follow its `primary_track_id` and step number to see where it interacted and how its energy changed.
3. **Energy per crystal** — `pet-events-deposits.csv` totals the energy left by all particles in each crystal for that event. Every positive total appears, including deposits below 350 keV.
4. **Coincidence decision** — `pet-events.csv` gives one row for the emitted pair. If exactly two crystals each collected at least 350 keV, the row records `coincidence=1` and identifies the two crystals.

### What runs during a PET simulation?

[`pet_ring.cc`](pet_ring.cc) is the project's only C++ source file. The compiled executable uses the installed Geant4 libraries and physics data. Running it in a configured Geant4 environment produces all four CSV files.

| Component | Role |
| --- | --- |
| `pet_ring.cc` | Defines the 32-crystal detector and the back-to-back photon source. Its scoring code records interactions and sums deposited energy by crystal. At the end of each event, its readout applies the 350 keV threshold, decides whether there was a coincidence, and records the result. |
| Geant4 | When the program calls `manager.BeamOn(events)`, Geant4 runs the event loop. It transports photons and secondary particles through the geometry, samples interactions using the configured physics list, and passes each step to the scoring code. |
| [CMakeLists.txt](CMakeLists.txt) | At build time, CMake finds Geant4 and configures the compiler and linker to build the `pet_ring` executable from `pet_ring.cc`. |
| [verify.py](verify.py) | After the cloud pilot finishes, this script reads the main event CSV, checks the 1,000 event IDs and coincidence decisions, validates the recorded pairs and energies for coincidences, and prints the coincidence count. |
| [GitHub Actions workflow](.github/workflows/pet.yml) | Sets up Geant4 11.4 and the build tools on a cloud runner, builds the executable, runs 1,000 events, calls `verify.py`, and uploads the four CSVs as the `pet-ring-results` artifact. |

### How CMake finds Geant4

During configuration, `find_package(Geant4 REQUIRED)` reads `Geant4Config.cmake` to learn which headers and libraries to use. You can give CMake the exact directory containing that file. Otherwise it checks its cached package path and configured search locations. The compiler uses the headers at build time, and the executable loads the linked libraries at runtime.

**On the project Mac**, the existing Geant4 11.4.2 build and its zsh environment script live alongside the PET repository. In Terminal, load that environment, confirm the package file exists, and configure the PET build:

```zsh
cd "$HOME/Documents/ChatGPT/GEANT4"
source ./geant4-11.4.2-env.sh
ls "$GEANT4_DIR/Geant4Config.cmake"
cd pet-example
cmake -S . -B build-pet -DGeant4_DIR="$GEANT4_DIR"
grep '^Geant4_DIR:' build-pet/CMakeCache.txt
```

The script sets the shell variable `GEANT4_DIR` to the local `geant4-v11.4.2-build` directory and sets the runtime library and physics-data paths. The mixed-case `Geant4_DIR` is CMake's setting. The final command shows the directory CMake selected. In the same terminal, build the executable and run the pilot:

```bash
cmake --build build-pet
./build-pet/pet_ring 1000 pet-events.csv
```

**On GitHub Actions**, the [workflow](.github/workflows/pet.yml) checks out the PET repository on an Ubuntu runner. Micromamba creates an environment named `pet` and installs `geant4=11.4`, CMake, Ninja, and a C++ compiler from conda-forge. CMake runs inside that environment and finds the runner's own Geant4 package. The runner then builds, simulates, verifies the event summary, and uploads the CSV files independently of the Mac.

### Geant4 callback order in `pet_ring.cc`

Before the first event, [`main()`](pet_ring.cc#L139-L155) sets the seed to `12345` and registers the detector, physics list, source, event action, and stepping action with the run manager. When `main()` constructs `Readout`, its constructor opens all four CSV files and writes their headers. Geant4 then calls the methods below in this order.

| When | Method | What happens |
| --- | --- | --- |
| Once, during `manager.Initialize()` | [`Ring::Construct()`](pet_ring.cc#L34-L49) | Places 32 BGO crystal sectors in the air-filled world. Their copy numbers, 0 through 31, become the crystal IDs in the CSVs. |
| First, for each event in `manager.BeamOn(events)` | [`PairSource::GeneratePrimaries()`](pet_ring.cc#L55-L64) | Samples one direction and fires the particle gun twice at the origin, creating two 511 keV photons traveling in opposite directions. |
| Before tracking starts | [`Readout::BeginOfEventAction()`](pet_ring.cc#L89-L94) | Saves the event ID, clears the 32 energy totals, and resets each photon's first crystal and process to `-1` and `none`. |
| After every transport step | [`Score::UserSteppingAction()`](pet_ring.cc#L118-L135) | For a step starting in a crystal, adds the deposited energy from the tracked particle to that crystal's total. For an original photon's electromagnetic interaction, it also records the process and remembers the first such interaction for that photon. |
| Once tracking finishes | [`Readout::EndOfEventAction()`](pet_ring.cc#L95-L109) | Scans the crystal totals and counts those at or above 350 keV. Exactly two fired crystals give a coincidence. |

#### Sequence diagram for one PET event

```mermaid
sequenceDiagram
    participant G as Geant4
    participant R as Ring
    participant P as PairSource
    participant S as Score
    participant E as Readout
    participant F as CSV files
    Note over G,F: Run setup (once)
    E->>F: Open all four files and write headers
    G->>R: Construct()
    Note over G,F: One event
    G->>P: GeneratePrimaries()
    P-->>G: Event with two back-to-back photons
    G->>E: BeginOfEventAction()
    E->>E: Reset energy totals and first-hit records
    loop Each transport step
        G->>S: UserSteppingAction(step)
        opt Step starts in a crystal
            S->>E: Add deposited energy to crystal total
            opt Primary photon undergoes an electromagnetic interaction
                S->>E: Save first crystal and process if unset
                S->>F: Append row to pet-events-interactions.csv
            end
        end
    end
    G->>E: EndOfEventAction()
    E->>F: pet-events-deposits.csv (one row per positive crystal total)
    E->>F: pet-events-first.csv (one row per primary photon)
    E->>F: pet-events.csv (one row with coincidence decision)
```

**When the CSV rows are written.** With `pet-events.csv` as the output name, the callbacks write the following rows in order.

1. **During stepping**, `Score` appends a row to `pet-events-interactions.csv` for each qualifying primary-photon interaction, including its crystal, process, and photon energies before and after the step.
2. **At event end**, `Readout` writes one row to `pet-events-deposits.csv` for each crystal with a positive total deposit, including crystals below threshold.
3. **After scanning the crystals**, `Readout` writes two rows to `pet-events-first.csv`, one for each original photon, using the first-interaction records saved during stepping.
4. **Last**, `Readout` writes one summary row to `pet-events.csv` with the fired-crystal count, coincidence flag, and the IDs and energies of up to two fired crystals.

### Worked example — event 90

In the [1,000-event cloud pilot](https://github.com/regmi-sijan/geant4-pet/actions/runs/50885572753), the photons first interacted in crystals **27 and 11**, directly opposite each other in the 32-crystal ring. The recorded coincidence was **11 and 26**. These are all the rows for event 90 from the original pilot, before direction and entry fields were added.

**`pet-events-first.csv`**

```csv
event_id,primary_track_id,first_crystal,first_process
90,1,27,compt
90,2,11,compt
```

**`pet-events-interactions.csv`**

```csv
event_id,primary_track_id,step,crystal,process,pre_keV,post_keV
90,2,2,11,compt,511,301.003206289
90,2,3,11,Rayl,301.003206289,301.003206289
90,2,4,11,phot,301.003206289,0
90,1,2,27,compt,511,354.940267161
90,1,4,26,Rayl,354.940267161,354.940267161
90,1,5,26,phot,354.940267161,0
```

**`pet-events-deposits.csv`**

```csv
event_id,crystal,energy_keV,above_threshold
90,11,511,1
90,26,354.940267161,1
90,27,156.059732839,0
```

**`pet-events.csv`**

```csv
event_id,fired_crystals,coincidence,crystal_a,crystal_b,energy_a_keV,energy_b_keV
90,2,1,11,26,511,354.94
```

Track 2 scattered and was absorbed in crystal 11, which collected all 511 keV. Track 1 underwent Compton scattering (`compt`) in crystal 27 and continued into neighboring crystal 26 with 354.94 keV. There it underwent Rayleigh scattering (`Rayl`) with unchanged energy, followed by photoelectric absorption (`phot`).

Crystal 27 collected only 156.06 keV, below the 350 keV firing threshold. Crystals 11 and 26 both passed, so the readout recorded that pair. Their IDs differ by 15, one crystal short of the directly opposite separation of 16.

### Other off-diagonal coincidences

In each event below, one photon Compton-scattered in its first crystal and was absorbed in a neighboring crystal. Only the neighbor reached the 350 keV threshold on that side of the ring. The other photon deposited all 511 keV in its first crystal. Both pair columns list crystal IDs in ascending order.

| Event | First crystal pair | Recorded pair | Why the pair shifted |
| --- | --- | --- | --- |
| 263 | 13, 29 | 14, 29 | Crystal 13 collected 17.90 keV from the Compton scatter. Crystal 14 collected the remaining 493.10 keV. |
| 421 | 6, 22 | 6, 23 | Crystal 22 collected 113.62 keV from the scatter. Crystal 23 collected the remaining 397.38 keV. |
| 661 | 15, 31 | 15, 30 | Crystal 31 collected 130.64 keV from the scatter. Crystal 30 collected the remaining 380.36 keV. |
| 832 | 6, 22 | 6, 23 | Crystal 22 collected 148.47 keV. After a further Rayleigh scatter there with no energy loss, the photon deposited 362.53 keV in crystal 23. |

![Five PET rings showing first and recorded pairs for events 90, 263, 421, 661 and 832](docs/off-diagonal-events.png)

Each panel shows one event on the 32-crystal ring. The dashed blue line joins the two first-interaction crystals. The solid orange line joins the two crystals that reached 350 keV. The lines share one endpoint in every panel, while the other endpoint shifts by one crystal.
