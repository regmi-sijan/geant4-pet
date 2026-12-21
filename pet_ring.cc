#include "FTFP_BERT.hh"
#include "G4Box.hh"
#include "G4Event.hh"
#include "G4Gamma.hh"
#include "G4LogicalVolume.hh"
#include "G4NistManager.hh"
#include "G4PVPlacement.hh"
#include "G4ParticleGun.hh"
#include "G4PhysicalConstants.hh"
#include "G4RandomDirection.hh"
#include "G4RunManager.hh"
#include "G4Step.hh"
#include "G4VProcess.hh"
#include "G4Transform3D.hh"
#include "G4SystemOfUnits.hh"
#include "G4Tubs.hh"
#include "G4UserEventAction.hh"
#include "G4UserSteppingAction.hh"
#include "G4VUserDetectorConstruction.hh"
#include "G4VUserPrimaryGeneratorAction.hh"
#include "Randomize.hh"
#include <array>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <iomanip>
#include <stdexcept>

constexpr int crystals = 32;

class Ring : public G4VUserDetectorConstruction {
 public:
  G4LogicalVolume* crystal = nullptr;
  G4VPhysicalVolume* Construct() override {
    auto* nist = G4NistManager::Instance();
    auto* world = new G4LogicalVolume(new G4Box("world", 30*cm, 30*cm, 30*cm),
        nist->FindOrBuildMaterial("G4_AIR"), "world");
    auto* root = new G4PVPlacement(nullptr, {}, world, "world", nullptr, false, 0);
    double pitch = twopi / crystals;
    crystal = new G4LogicalVolume(new G4Tubs("segment", 20*cm, 22*cm, 8*cm, 0, pitch),
        nist->FindOrBuildMaterial("G4_BGO"), "crystal");
    for (int i = 0; i < crystals; ++i) {
      G4RotationMatrix rotation;
      rotation.rotateZ(i * pitch);
      new G4PVPlacement(G4Transform3D(rotation, G4ThreeVector()), crystal, "crystal",
                        world, false, i);
    }
    return root;
  }
};

class PairSource : public G4VUserPrimaryGeneratorAction {
  G4ParticleGun gun{1};
 public:
  void GeneratePrimaries(G4Event* event) override {
    auto direction = G4RandomDirection();
    gun.SetParticleDefinition(G4Gamma::GammaDefinition());
    gun.SetParticlePosition({});
    gun.SetParticleEnergy(511*keV);
    for (auto axis : {direction, -direction}) {
      gun.SetParticleMomentumDirection(axis);
      gun.GeneratePrimaryVertex(event);
    }
  }
};

class Readout : public G4UserEventAction {
 public:
  std::array<double, crystals> energy{};
  std::ofstream output;
  std::ofstream first, interactions, deposits;
  std::array<int,2> firstCell;
  std::array<std::string,2> firstProcess;
  std::array<G4ThreeVector,2> initialDirection;
  std::array<bool,2> enteredCrystal;
  int eventId = 0;
  explicit Readout(const char* path) {
    auto prefix = std::filesystem::path(path).replace_extension().string();
    for (auto* stream : {&first, &interactions, &deposits})
      stream->exceptions(std::ios::failbit | std::ios::badbit);
    first.open(prefix + "-first.csv");
    interactions.open(prefix + "-interactions.csv");
    deposits.open(prefix + "-deposits.csv");
    first << "event_id,primary_track_id,first_crystal,first_process,dir_x,dir_y,dir_z,entered_crystal\n" << std::setprecision(17);
    interactions << "event_id,primary_track_id,step,crystal,process,pre_keV,post_keV\n" << std::setprecision(12);
    deposits << "event_id,crystal,energy_keV,above_threshold\n" << std::setprecision(12);
    output.exceptions(std::ios::failbit | std::ios::badbit);
    output.open(path);
    output << "event_id,fired_crystals,coincidence,crystal_a,crystal_b,energy_a_keV,energy_b_keV\n";
  }
  void BeginOfEventAction(const G4Event* event) override {
    eventId = event->GetEventID();
    energy.fill(0);
    enteredCrystal.fill(false);
    firstCell.fill(-1);
    firstProcess.fill("none");
  }
  void EndOfEventAction(const G4Event* event) override {
    int count = 0, a = -1, b = -1;
    for (int i = 0; i < crystals; ++i) {
      if (energy[i] > 0)
        deposits << eventId << ',' << i << ',' << energy[i]/keV << ',' << (energy[i]>=350*keV) << '\n';
      if (energy[i] < 350*keV) continue;
      if (count == 0) a = i;
      if (count == 1) b = i;
      ++count;
    }
    for (int i=0; i<2; ++i)
      first << eventId << ',' << i+1 << ',' << firstCell[i] << ',' << firstProcess[i]
            << ',' << initialDirection[i].x() << ',' << initialDirection[i].y()
            << ',' << initialDirection[i].z() << ',' << enteredCrystal[i] << '\n';
    output << event->GetEventID() << ',' << count << ',' << (count == 2) << ','
           << a << ',' << b << ',' << (a < 0 ? 0 : energy[a]/keV) << ','
           << (b < 0 ? 0 : energy[b]/keV) << '\n';
  }
};

class Score : public G4UserSteppingAction {
  const Ring& ring;
  Readout& readout;
 public:
  Score(const Ring& r, Readout& out) : ring(r), readout(out) {}
  void UserSteppingAction(const G4Step* step) override {
    auto volume = step->GetPreStepPoint()->GetPhysicalVolume();
    auto* track = step->GetTrack();
    if (track->GetParentID() == 0 && track->GetCurrentStepNumber() == 1)
      readout.initialDirection.at(track->GetTrackID()-1) = track->GetVertexMomentumDirection();
    if (volume->GetLogicalVolume() != ring.crystal) return;
    const int cell = volume->GetCopyNo();
    readout.energy.at(cell) += step->GetTotalEnergyDeposit();
    if (track->GetParentID() == 0)
      readout.enteredCrystal.at(track->GetTrackID()-1) = true;
    auto* post = step->GetPostStepPoint();
    auto* process = post->GetProcessDefinedStep();
    if (track->GetParentID() != 0 || !process || process->GetProcessType() != fElectromagnetic) return;
    int id = track->GetTrackID();
    const auto& name = process->GetProcessName();
    if (readout.firstCell.at(id-1) == -1) {
      readout.firstCell[id-1] = cell;
      readout.firstProcess[id-1] = name;
    }
    readout.interactions << readout.eventId << ',' << id << ',' << track->GetCurrentStepNumber()
      << ',' << cell << ',' << name << ',' << step->GetPreStepPoint()->GetKineticEnergy()/keV
      << ',' << post->GetKineticEnergy()/keV << '\n';
  }
};

int main(int argc, char** argv) {
  try {
    if (argc != 3) throw std::runtime_error("Usage: pet_ring EVENTS OUTPUT.csv");
    int events = std::stoi(argv[1]);
    if (events < 1) throw std::runtime_error("EVENTS must be positive");
    G4Random::setTheSeed(12345);
    G4RunManager manager;
    auto* ring = new Ring;
    manager.SetUserInitialization(ring);
    manager.SetUserInitialization(new FTFP_BERT(0));
    auto* readout = new Readout(argv[2]);
    manager.SetUserAction(new PairSource);
    manager.SetUserAction(readout);
    manager.SetUserAction(new Score(*ring, *readout));
    manager.Initialize();
    manager.BeamOn(events);
    readout->output.close();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
