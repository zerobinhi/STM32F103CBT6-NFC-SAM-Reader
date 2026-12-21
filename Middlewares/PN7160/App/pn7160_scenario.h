/*
 * pn7160_scenario.h - NFC scenario selection
 *
 * The F103 SAM reader ships with the RW (read/write card) scenario.
 * Change the single define below if another bundled scenario is needed.
 * FW update files are intentionally not part of this project.
 */
#ifndef PN7160_SCENARIO_H
#define PN7160_SCENARIO_H

#define PN7160_SCENARIO_RW        1
#define PN7160_SCENARIO_P2P       2
#define PN7160_SCENARIO_CE        3
#define PN7160_SCENARIO_RW_CE     4

/* Only change this line */
#define PN7160_SCENARIO PN7160_SCENARIO_RW

#endif /* PN7160_SCENARIO_H */
