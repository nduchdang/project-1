
#ifndef MNIST_H
#define MNIST_H

#include <stddef.h>
#include "tensor.h"

/* MNIST image configuration */
#define MNIST_IMAGE_ROWS 28
#define MNIST_IMAGE_COLS 28
#define MNIST_IMAGE_SIZE 784

/* IDX magic numbers */
#define MNIST_IMAGE_MAGIC 2051
#define MNIST_LABEL_MAGIC 2049

/* MNIST error codes */
typedef enum {
    MNIST_SUCCESS = 0,
    MNIST_ERROR_FILE = -1,
    MNIST_ERROR_HEADER = -2,
    MNIST_ERROR_INDEX = -3,
    MNIST_ERROR_MEMORY = -4,
    MNIST_ERROR_TENSOR = -5,
    MNIST_ERROR_LABEL = -6
} MNISTStatus;

/*
 * Load one MNIST image and its label.
 *
 * image_path: path to image IDX file
 * label_path: path to label IDX file
 * index:      image index to load (starting from 0)
 * image:      output Tensor pointer (allocated by function)
 * label:      output label (0-9)
 *
 * Output:
 *   Tensor shape: [28, 28]
 *   Tensor dtype: TENSOR_FLOAT32
 *
 * Return:
 *   MNIST_SUCCESS on success
 *   Negative error code on failure
 */
int mnist_load_image(
    const char *image_path,
    const char *label_path,
    size_t index,
    Tensor **image,
    int *label
);

#endif
