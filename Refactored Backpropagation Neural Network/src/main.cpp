#include <Arduino.h>

#include "AnnConfig.h"
#include "NetworkReporter.h"
#include "NeuralNetwork.h"

namespace {

NeuralNetwork network;
NetworkReporter reporter(network);
bool isTrained = false;

} // namespace

void setup() {
  Serial.begin(115200);

#ifdef ESP32
  randomSeed(esp_random());
#else
  randomSeed(micros());
#endif

  network.initializeWeights();

  Serial.println("Initial/Untrained Network Outputs:");
  reporter.printPatternDump();
}

void loop() {
  // If the training loop finished successfully, stop processing.
  if (isTrained) {
    delay(1000);
    return;
  }

  long trainingCycle;
  int reportCounter = 1;
  float currentError = 0.0;

  for (trainingCycle = 1; trainingCycle < 2147483647; trainingCycle++) {
    currentError = network.trainCycle();

    // Telemetry display logic: reports at cycle 1, then every 1000 cycles.
    reportCounter--;
    if (reportCounter == 0) {
      reporter.printTrainingProgress(trainingCycle, currentError);
      reportCounter = (trainingCycle == 1) ? 999 : 1000;
    }

    // Convergence validation check.
    if (currentError < AnnConfig::Success) {
      break;
    }
  }

  reporter.printFinalResult(trainingCycle, currentError);
  isTrained = true;
}
