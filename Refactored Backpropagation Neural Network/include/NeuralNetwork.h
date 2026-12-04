#ifndef NEURAL_NETWORK_H
#define NEURAL_NETWORK_H

#include "AnnConfig.h"

// 3-layer MLP (7 inputs -> 8 hidden -> 4 outputs) with sigmoid activation.
// Bias is stored as an extra row in each weight matrix, matching the sketch.
class NeuralNetwork {
public:
  NeuralNetwork();

  // Initializes weights and zeroes momentum buffers. Uses random(100), so the
  // caller must seed the Arduino PRNG beforehand.
  void initializeWeights();

  // Single-pass inference for one pattern; fills hidden_ and output_.
  void forwardPass(int patternIndex);

  // One full training cycle: weak shuffle, then online backpropagation with
  // momentum over all patterns. Returns accumulated squared error / 2.
  float trainCycle();

  const float *output() const { return output_; }

private:
  float hidden_[AnnConfig::HiddenNodes];
  float output_[AnnConfig::OutputNodes];

  float hiddenWeights_[AnnConfig::InputNodes + 1][AnnConfig::HiddenNodes];
  float outputWeights_[AnnConfig::HiddenNodes + 1][AnnConfig::OutputNodes];

  float hiddenDelta_[AnnConfig::HiddenNodes];
  float outputDelta_[AnnConfig::OutputNodes];

  float changeHiddenWeights_[AnnConfig::InputNodes + 1][AnnConfig::HiddenNodes];
  float changeOutputWeights_[AnnConfig::HiddenNodes + 1][AnnConfig::OutputNodes];

  int randomizedIndex_[AnnConfig::PatternCount];
};

#endif // NEURAL_NETWORK_H
