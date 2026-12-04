#ifndef ANN_CONFIG_H
#define ANN_CONFIG_H

#include <stdint.h>

// Network configuration and training data, ported from
// ArtificialNeuralNetwork.ino.
namespace AnnConfig {

constexpr int PatternCount = 10;
constexpr int InputNodes = 7;
constexpr int HiddenNodes = 8;
constexpr int OutputNodes = 4;

constexpr float LearningRate = 0.3f;
constexpr float Momentum = 0.9f;
constexpr float InitialWeightMax = 0.5f;
constexpr float Success = 0.0004f;

// 7-segment input patterns (0-9).
constexpr uint8_t Input[PatternCount][InputNodes] = {
    {1, 1, 1, 1, 1, 1, 0}, // 0
    {0, 1, 1, 0, 0, 0, 0}, // 1
    {1, 1, 0, 1, 1, 0, 1}, // 2
    {1, 1, 1, 1, 0, 0, 1}, // 3
    {0, 1, 1, 0, 0, 1, 1}, // 4
    {1, 0, 1, 1, 0, 1, 1}, // 5
    {0, 0, 1, 1, 1, 1, 1}, // 6
    {1, 1, 1, 0, 0, 0, 0}, // 7
    {1, 1, 1, 1, 1, 1, 1}, // 8
    {1, 1, 1, 0, 0, 1, 1}  // 9
};

// 4-bit binary target outputs.
constexpr uint8_t Target[PatternCount][OutputNodes] = {
    {0, 0, 0, 0},
    {0, 0, 0, 1},
    {0, 0, 1, 0},
    {0, 0, 1, 1},
    {0, 1, 0, 0},
    {0, 1, 0, 1},
    {0, 1, 1, 0},
    {0, 1, 1, 1},
    {1, 0, 0, 0},
    {1, 0, 0, 1}
};

} // namespace AnnConfig

#endif // ANN_CONFIG_H
