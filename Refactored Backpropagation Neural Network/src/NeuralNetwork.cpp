#include "NeuralNetwork.h"

#include <Arduino.h>
#include <math.h>

NeuralNetwork::NeuralNetwork()
    : hidden_(), output_(), hiddenWeights_(), outputWeights_(), hiddenDelta_(),
      outputDelta_(), changeHiddenWeights_(), changeOutputWeights_(),
      randomizedIndex_() {
  for (int p = 0; p < AnnConfig::PatternCount; p++) {
    randomizedIndex_[p] = p;
  }
}

void NeuralNetwork::initializeWeights() {
  // Initialize hidden weights & momentum buffers (bias row included).
  for (int i = 0; i < AnnConfig::HiddenNodes; i++) {
    for (int j = 0; j <= AnnConfig::InputNodes; j++) {
      changeHiddenWeights_[j][i] = 0.0;
      float rando = float(random(100)) / 100.0;
      hiddenWeights_[j][i] =
          2.0 * (rando - 0.5) * AnnConfig::InitialWeightMax;
    }
  }

  // Initialize output weights & momentum buffers (bias row included).
  for (int i = 0; i < AnnConfig::OutputNodes; i++) {
    for (int j = 0; j <= AnnConfig::HiddenNodes; j++) {
      changeOutputWeights_[j][i] = 0.0;
      float rando = float(random(100)) / 100.0;
      outputWeights_[j][i] =
          2.0 * (rando - 0.5) * AnnConfig::InitialWeightMax;
    }
  }
}

void NeuralNetwork::forwardPass(int patternIndex) {
  // Compute hidden layer activations.
  for (int i = 0; i < AnnConfig::HiddenNodes; i++) {
    float accum = hiddenWeights_[AnnConfig::InputNodes][i]; // Bias node
    for (int j = 0; j < AnnConfig::InputNodes; j++) {
      accum += AnnConfig::Input[patternIndex][j] * hiddenWeights_[j][i];
    }
    hidden_[i] = 1.0 / (1.0 + exp(-accum));
  }

  // Compute output layer activations.
  for (int i = 0; i < AnnConfig::OutputNodes; i++) {
    float accum = outputWeights_[AnnConfig::HiddenNodes][i]; // Bias node
    for (int j = 0; j < AnnConfig::HiddenNodes; j++) {
      accum += hidden_[j] * outputWeights_[j][i];
    }
    output_[i] = 1.0 / (1.0 + exp(-accum));
  }
}

float NeuralNetwork::trainCycle() {
  // Weak shuffle: one random swap per element, same as the sketch.
  for (int p = 0; p < AnnConfig::PatternCount; p++) {
    int q = random(AnnConfig::PatternCount);
    int temp = randomizedIndex_[p];
    randomizedIndex_[p] = randomizedIndex_[q];
    randomizedIndex_[q] = temp;
  }

  float currentError = 0.0;

  for (int q = 0; q < AnnConfig::PatternCount; q++) {
    int p = randomizedIndex_[q];

    // 1. Feedforward propagation.
    forwardPass(p);

    // 2. Output layer errors & deltas.
    for (int i = 0; i < AnnConfig::OutputNodes; i++) {
      float diff = AnnConfig::Target[p][i] - output_[i];
      outputDelta_[i] = diff * output_[i] * (1.0 - output_[i]);
      currentError += 0.5 * diff * diff;
    }

    // 3. Backpropagate errors to hidden layer. Uses output weights from
    // before this pattern's weight update.
    for (int i = 0; i < AnnConfig::HiddenNodes; i++) {
      float accum = 0.0;
      for (int j = 0; j < AnnConfig::OutputNodes; j++) {
        accum += outputWeights_[i][j] * outputDelta_[j];
      }
      hiddenDelta_[i] = accum * hidden_[i] * (1.0 - hidden_[i]);
    }

    // 4. Update input -> hidden weights (bias row first).
    for (int i = 0; i < AnnConfig::HiddenNodes; i++) {
      changeHiddenWeights_[AnnConfig::InputNodes][i] =
          (AnnConfig::LearningRate * hiddenDelta_[i]) +
          (AnnConfig::Momentum * changeHiddenWeights_[AnnConfig::InputNodes][i]);
      hiddenWeights_[AnnConfig::InputNodes][i] +=
          changeHiddenWeights_[AnnConfig::InputNodes][i];
      for (int j = 0; j < AnnConfig::InputNodes; j++) {
        changeHiddenWeights_[j][i] =
            (AnnConfig::LearningRate * AnnConfig::Input[p][j] * hiddenDelta_[i]) +
            (AnnConfig::Momentum * changeHiddenWeights_[j][i]);
        hiddenWeights_[j][i] += changeHiddenWeights_[j][i];
      }
    }

    // 5. Update hidden -> output weights (bias row first).
    for (int i = 0; i < AnnConfig::OutputNodes; i++) {
      changeOutputWeights_[AnnConfig::HiddenNodes][i] =
          (AnnConfig::LearningRate * outputDelta_[i]) +
          (AnnConfig::Momentum * changeOutputWeights_[AnnConfig::HiddenNodes][i]);
      outputWeights_[AnnConfig::HiddenNodes][i] +=
          changeOutputWeights_[AnnConfig::HiddenNodes][i];
      for (int j = 0; j < AnnConfig::HiddenNodes; j++) {
        changeOutputWeights_[j][i] =
            (AnnConfig::LearningRate * hidden_[j] * outputDelta_[i]) +
            (AnnConfig::Momentum * changeOutputWeights_[j][i]);
        outputWeights_[j][i] += changeOutputWeights_[j][i];
      }
    }
  }

  return currentError;
}
