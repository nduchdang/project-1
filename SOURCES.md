# Sources and Attribution

## Original RANC project

This repository is based on the original RANC project by the University of
Arizona Reconfigurable Computing Lab (UA-RCL).

Original repository:
https://github.com/UA-RCL/RANC

The original project documentation, source files, license, and citation
information are retained in this fork. Please refer to the upstream
`LICENSE` and `CITATION.cff` files for the original project's licensing
and citation requirements.

## TeaLayer 2.0

The TeaLayer 2.0 implementation and RANC utility code are derived from
the upstream RANC project.

Upstream source:
https://github.com/UA-RCL/RANC/tree/master/software/tealayers

## MNIST work in this fork

The MNIST training workflow uses the RANC/TeaLayer 2.0 code and the
TensorFlow-based environment described in the project work.

The `software/tealayers/tealayer2.0/tealayer2/tea.py` file contains
a modified rounding-gradient implementation using TensorFlow custom
gradients (straight-through estimator).

The trained model and its metadata are stored in `mnist_output/`:

- `mnist_config_1.json`: exported trained network configuration.
- `model_meta.json`: input slices, class count, and pooling configuration.

The trained model was produced by the MNIST training workflow in
`software/mnist/mnist_sweep.py`.

## Generated files excluded from this commit

The MNIST dataset, Python virtual environment, cache files, and NumPy
prediction arrays are not included in this commit.
