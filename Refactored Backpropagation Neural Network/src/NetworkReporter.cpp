#include "NetworkReporter.h"

#include <Arduino.h>

NetworkReporter::NetworkReporter(NeuralNetwork &network) : network_(network) {}

void NetworkReporter::printPatternDump() {
  for (int p = 0; p < AnnConfig::PatternCount; p++) {
    Serial.print("  Pattern [");
    Serial.print(p);
    Serial.print("] In: ");
    for (int i = 0; i < AnnConfig::InputNodes; i++) {
      Serial.print(AnnConfig::Input[p][i]);
      Serial.print(" ");
    }
    Serial.print(" | Target: ");
    for (int i = 0; i < AnnConfig::OutputNodes; i++) {
      Serial.print(AnnConfig::Target[p][i]);
      Serial.print(" ");
    }

    // Execute inference so the dump reflects current network state.
    network_.forwardPass(p);

    Serial.print(" | Model Prediction: ");
    const float *output = network_.output();
    for (int i = 0; i < AnnConfig::OutputNodes; i++) {
      Serial.print(output[i], 4);
      Serial.print(" ");
    }
    Serial.println();
  }
}

void NetworkReporter::printTrainingProgress(long trainingCycle,
                                           float currentError) {
  Serial.println();
  Serial.print("TrainingCycle: ");
  Serial.print(trainingCycle);
  Serial.print("  Current Loss Error = ");
  Serial.println(currentError, 5);

  printPatternDump();
}

void NetworkReporter::printFinalResult(long trainingCycle,
                                       float currentError) {
  Serial.println("\n------------------------------------");
  Serial.print("Training Set Solved at Cycle: ");
  Serial.println(trainingCycle);
  Serial.print("Final Success Error = ");
  Serial.println(currentError, 5);
  printPatternDump();
  Serial.println("------------------------------------");
}
