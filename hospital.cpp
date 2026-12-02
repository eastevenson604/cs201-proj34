/* Hospital Simulation - console version
 *
 * Runs the same simulation as the GUI (Simulation.h) and prints each time
 * step to the terminal. Each step does the following, in order:
 *   1. Update condition levels (treated patients improve, waiting ones worsen).
 *   2. Discharge patients with condition level 0.
 *   3. Return patients whose doctor's shift ended to the queue.
 *   4. Admit scheduled and randomly generated arrivals.
 *   5. Assign waiting patients to available on-shift doctors.
 *
 * Usage: ./hospital [hours]   (default: 24)
 */

#include <cstdlib>
#include <ctime>
#include <iostream>
#include <string>
#include <vector>

#include "BTree.h"
#include "CSVLoader.h"
#include "Hospital_Types.h"
#include "Simulation.h"

int main(int argc, char* argv[]) {
    std::srand(static_cast<unsigned>(std::time(nullptr)));

    int hours = 24;
    if (argc > 1) {
        try {
            hours = std::stoi(argv[1]);
        } catch (const std::exception&) {
            std::cerr << "Usage: " << argv[0] << " [hours]\n";
            return 1;
        }
        if (hours < 1) {
            std::cerr << "Hours must be at least 1.\n";
            return 1;
        }
    }

    BTree<Doctor> doctorTree(3);
    BTree<Patient> patientTree(3);
    std::vector<Doctor> roster;
    std::vector<Patient> scheduled;

    if (!CSVLoader::loadDoctors("doctors.csv", doctorTree, &roster)) return 1;
    if (!CSVLoader::loadPatients("patients.csv", scheduled)) return 1;

    std::cout << "Loaded " << roster.size() << " doctors and " << scheduled.size()
              << " scheduled patients. Simulating " << hours << " hours.\n";

    HospitalSimulation sim(patientTree, doctorTree, roster, scheduled);
    for (int i = 0; i < hours; i++) {
        sim.step();
    }

    std::cout << "\n=== Summary after " << hours << " hours ===\n"
              << "  Discharged:        " << sim.getDischargedCount() << "\n"
              << "  Still admitted:    " << sim.getActiveCount() << "\n"
              << "  Waiting in queue:  " << sim.getWaitingCount() << "\n"
              << "  Not yet arrived:   " << sim.getScheduledPatients().size() << "\n";

    return 0;
}
