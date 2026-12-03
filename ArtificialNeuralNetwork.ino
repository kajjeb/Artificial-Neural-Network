// Refactored Backpropagation Neural Network
// Based on architecture by Ralph Heymsfeld (28/06/2018)

#include <math.h>

/******************************************************************
 * Network Configuration
 ******************************************************************/
const int PatternCount = 10;
const int InputNodes = 7;
const int HiddenNodes = 8;
const int OutputNodes = 4;

const float LearningRate = 0.3;
const float Momentum = 0.9;
const float InitialWeightMax = 0.5;
const float Success = 0.0004;

// 7-Segment Input Patterns (0-9)
const byte Input[PatternCount][InputNodes] = {
  { 1, 1, 1, 1, 1, 1, 0 },  // 0
  { 0, 1, 1, 0, 0, 0, 0 },  // 1
  { 1, 1, 0, 1, 1, 0, 1 },  // 2
  { 1, 1, 1, 1, 0, 0, 1 },  // 3
  { 0, 1, 1, 0, 0, 1, 1 },  // 4
  { 1, 0, 1, 1, 0, 1, 1 },  // 5
  { 0, 0, 1, 1, 1, 1, 1 },  // 6
  { 1, 1, 1, 0, 0, 0, 0 },  // 7 
  { 1, 1, 1, 1, 1, 1, 1 },  // 8
  { 1, 1, 1, 0, 0, 1, 1 }   // 9
}; 

// 4-Bit Binary Target Outputs
const byte Target[PatternCount][OutputNodes] = {
  { 0, 0, 0, 0 },  
  { 0, 0, 0, 1 }, 
  { 0, 0, 1, 0 }, 
  { 0, 0, 1, 1 }, 
  { 0, 1, 0, 0 }, 
  { 0, 1, 0, 1 }, 
  { 0, 1, 1, 0 }, 
  { 0, 1, 1, 1 }, 
  { 1, 0, 0, 0 }, 
  { 1, 0, 0, 1 } 
};

/******************************************************************
 * Persistent Network State (Weights and Buffers)
 ******************************************************************/
float Hidden[HiddenNodes];
float Output[OutputNodes];

float HiddenWeights[InputNodes + 1][HiddenNodes]; // Includes bias row
float OutputWeights[HiddenNodes + 1][OutputNodes]; // Includes bias row

float HiddenDelta[HiddenNodes];
float OutputDelta[OutputNodes];

float ChangeHiddenWeights[InputNodes + 1][HiddenNodes];
float ChangeOutputWeights[HiddenNodes + 1][OutputNodes];

int RandomizedIndex[PatternCount];
bool isTrained = false;

// Forward Declarations
void runFeedForward(int patternIdx);
void toTerminal();

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random()); // Seed the Arduino pseudo-random generator with true hardware entropy
  
  // Initialize randomized indexing array
  for (int p = 0; p < PatternCount; p++) {    
    RandomizedIndex[p] = p;
  }

  // Initialize Hidden Weights & Momentum Buffers
  for (int i = 0; i < HiddenNodes; i++) {    
    for (int j = 0; j <= InputNodes; j++) { 
      ChangeHiddenWeights[j][i] = 0.0;
      float rando = float(random(100)) / 100.0;
      HiddenWeights[j][i] = 2.0 * (rando - 0.5) * InitialWeightMax;
    }
  }

  // Initialize Output Weights & Momentum Buffers
  for (int i = 0; i < OutputNodes; i++) {    
    for (int j = 0; j <= HiddenNodes; j++) {
      ChangeOutputWeights[j][i] = 0.0;  
      float rando = float(random(100)) / 100.0;        
      OutputWeights[j][i] = 2.0 * (rando - 0.5) * InitialWeightMax;
    }
  }

  Serial.println("Initial/Untrained Network Outputs:");
  toTerminal();
}  

void loop() {
  // If the training loop finished successfully, stop processing
  if (isTrained) {
    delay(1000);
    return;
  }

  long trainingCycle;
  int reportCounter = 1;
  float currentError = 0.0;

  for (trainingCycle = 1; trainingCycle < 2147483647; trainingCycle++) {    
    
    // Shuffle Pattern Indices for Stochastic Gradient Descent
    for (int p = 0; p < PatternCount; p++) {
      int q = random(PatternCount);
      int temp = RandomizedIndex[p]; 
      RandomizedIndex[p] = RandomizedIndex[q]; 
      RandomizedIndex[q] = temp;
    }
    
    currentError = 0.0;

    // Cycle through training steps
    for (int q = 0; q < PatternCount; q++) {    
      int p = RandomizedIndex[q];

      // 1. Feedforward propagation
      runFeedForward(p);

      // 2. Compute Output Layer Errors & Deltas
      for (int i = 0; i < OutputNodes; i++) {    
        float diff = Target[p][i] - Output[i];
        OutputDelta[i] = diff * Output[i] * (1.0 - Output[i]);   
        currentError += 0.5 * diff * diff;
      }

      // 3. Backpropagate Errors to Hidden Layer
      for (int i = 0; i < HiddenNodes; i++) {    
        float accum = 0.0;
        for (int j = 0; j < OutputNodes; j++) {
          accum += OutputWeights[i][j] * OutputDelta[j];
        }
        HiddenDelta[i] = accum * Hidden[i] * (1.0 - Hidden[i]);
      }

      // 4. Update Input -> Hidden Weights
      for (int i = 0; i < HiddenNodes; i++) {     
        ChangeHiddenWeights[InputNodes][i] = (LearningRate * HiddenDelta[i]) + (Momentum * ChangeHiddenWeights[InputNodes][i]);
        HiddenWeights[InputNodes][i] += ChangeHiddenWeights[InputNodes][i];
        for (int j = 0; j < InputNodes; j++) { 
          ChangeHiddenWeights[j][i] = (LearningRate * Input[p][j] * HiddenDelta[i]) + (Momentum * ChangeHiddenWeights[j][i]);
          HiddenWeights[j][i] += ChangeHiddenWeights[j][i];
        }
      }

      // 5. Update Hidden -> Output Weights
      for (int i = 0; i < OutputNodes; i++) {    
        ChangeOutputWeights[HiddenNodes][i] = (LearningRate * OutputDelta[i]) + (Momentum * ChangeOutputWeights[HiddenNodes][i]);
        OutputWeights[HiddenNodes][i] += ChangeOutputWeights[HiddenNodes][i];
        for (int j = 0; j < HiddenNodes; j++) {
          ChangeOutputWeights[j][i] = (LearningRate * Hidden[j] * OutputDelta[i]) + (Momentum * ChangeOutputWeights[j][i]);
          OutputWeights[j][i] += ChangeOutputWeights[j][i];
        }
      }
    }

    // Telemetry display logic
    reportCounter--;
    if (reportCounter == 0) {
      Serial.println(); 
      Serial.print("TrainingCycle: ");
      Serial.print(trainingCycle);
      Serial.print("  Current Loss Error = ");
      Serial.println(currentError, 5);

      toTerminal();
      reportCounter = (trainingCycle == 1) ? 999 : 1000;
    }    

    // Convergence Validation Check
    if (currentError < Success) {
      break;
    }  
  }

  // Print Final Solved Weights State
  Serial.println("\n------------------------------------");
  Serial.print("Training Set Solved at Cycle: ");
  Serial.println(trainingCycle);
  Serial.print("Final Success Error = ");
  Serial.println(currentError, 5);
  toTerminal();
  Serial.println("------------------------------------"); 
  
  isTrained = true; 
}

// Unified Single-Pass Inference Engine
void runFeedForward(int patternIdx) {
  // Compute Hidden Layer Activations
  for (int i = 0; i < HiddenNodes; i++) {    
    float accum = HiddenWeights[InputNodes][i]; // Bias node activation
    for (int j = 0; j < InputNodes; j++) {
      accum += Input[patternIdx][j] * HiddenWeights[j][i];
    }
    Hidden[i] = 1.0 / (1.0 + exp(-accum));
  }

  // Compute Output Layer Activations
  for (int i = 0; i < OutputNodes; i++) {    
    float accum = OutputWeights[HiddenNodes][i]; // Bias node activation
    for (int j = 0; j < HiddenNodes; j++) {
      accum += Hidden[j] * OutputWeights[j][i];
    }
    Output[i] = 1.0 / (1.0 + exp(-accum));   
  }
}

// Utility to print status to Serial Monitor
void toTerminal() {
  for (int p = 0; p < PatternCount; p++) { 
    Serial.print("  Pattern [");
    Serial.print(p);
    Serial.print("] In: ");
    for (int i = 0; i < InputNodes; i++) {
      Serial.print(Input[p][i]);
      Serial.print(" ");
    }
    Serial.print(" | Target: ");
    for (int i = 0; i < OutputNodes; i++) {
      Serial.print(Target[p][i]);
      Serial.print(" ");
    }
    
    // Execute dynamic inference block to output current network prediction state
    runFeedForward(p);
    
    Serial.print(" | Model Prediction: ");
    for (int i = 0; i < OutputNodes; i++) {       
      Serial.print(Output[i], 4);
      Serial.print(" ");
    }
    Serial.println();
  }
}
