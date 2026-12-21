# PET ring in Geant4

![Transverse view of the 32-sector BGO PET detector with a central source and two oppositely directed photons](docs/pet-ring.svg)

The orange arrows show one possible emission direction in the plane of the ring.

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

1. **First interaction** — `pet-events-first.csv` gives one row per original photon, with its first crystal and electromagnetic process. A crystal ID of `-1` means the photon had no such interaction in the ring.
2. **Interaction history** — `pet-events-interactions.csv` records each electromagnetic interaction of an original photon inside a crystal. Follow its `primary_track_id` and step number to see where it interacted and how its energy changed.
3. **Energy per crystal** — `pet-events-deposits.csv` totals the energy left by all particles in each crystal for that event. Every positive total appears, including deposits below 350 keV.
4. **Coincidence decision** — `pet-events.csv` gives one row for the emitted pair. If exactly two crystals each collected at least 350 keV, the row records `coincidence=1` and identifies the two crystals.

CMakeLists.txt builds the executable against Geant4.
In a configured Geant4 environment:

```bash
cmake -S . -B build-pet
cmake --build build-pet
./build-pet/pet_ring 1000 pet-events.csv
```
