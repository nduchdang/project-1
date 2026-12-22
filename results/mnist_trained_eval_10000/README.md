# MNIST Trained Model Evaluation — 10,000 Images

## Configuration
- Dataset: MNIST test set
- Number of images: 10,000
- Model: TeaLayer 2.0, Config 1
- C simulator: ranc_sim.exe
- Output neurons: 250
- Classes: 10
- Pooling: AdditivePooling, step = 10

## Accuracy

| Metric | Correct | Accuracy |
|---|---:|---:|
| C simulator | 9,219 / 10,000 | 92.19% |
| Python / TensorFlow reference | 9,219 / 10,000 | 92.19% |

## Prediction Agreement
- Identical C and Python predictions: 10,000 / 10,000
- Agreement: 100%
- Mismatches: 0

## Per-class C Accuracy

| Class | Correct / Total | Accuracy |
|---|---:|---:|
| 0 | 954 / 980 | 97.35% |
| 1 | 1,122 / 1,135 | 98.85% |
| 2 | 974 / 1,032 | 94.38% |
| 3 | 944 / 1,010 | 93.47% |
| 4 | 942 / 982 | 95.93% |
| 5 | 810 / 892 | 90.81% |
| 6 | 890 / 958 | 92.90% |
| 7 | 948 / 1,028 | 92.22% |
| 8 | 810 / 974 | 83.16% |
| 9 | 825 / 1,009 | 81.76% |

## Output Files
- summary.csv: simulation summary.
- per_core.csv: per-core profiler statistics.
- output.txt: raw simulator output (kept locally, not committed).

## Conclusion
The C simulator produced exactly the same predictions as the Python/TensorFlow reference for all 10,000 MNIST test images. Both achieved 92.19% accuracy.

This confirms prediction parity for this trained model and this test set.
