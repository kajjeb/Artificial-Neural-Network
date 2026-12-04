#ifndef NETWORK_REPORTER_H
#define NETWORK_REPORTER_H

#include "NeuralNetwork.h"

// Serial reporting for the one-shot training flow.
class NetworkReporter {
public:
  explicit NetworkReporter(NeuralNetwork &network);

  // Prints the 10-line pattern dump (each line runs inference first).
  void printPatternDump();

  // Prints "\nTrainingCycle: N  Current Loss Error = E.EEEEE" then the dump.
  void printTrainingProgress(long trainingCycle, float currentError);

  // Prints the final solved block, including separators and pattern dump.
  void printFinalResult(long trainingCycle, float currentError);

private:
  NeuralNetwork &network_;
};

#endif // NETWORK_REPORTER_H
