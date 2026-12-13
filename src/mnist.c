
#include "mnist.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>

/* =========================================================
 * 1. IDX HEADER STRUCTURES
 * ========================================================= */

typedef struct {
    uint32_t num_images;
    uint32_t rows;
    uint32_t cols;
} MNISTImageHeader;

typedef struct {
    uint32_t num_labels;
} MNISTLabelHeader;


/* =========================================================
 * 2. READ 32-BIT INTEGER (BIG-ENDIAN)
 * ========================================================= */

/*
 * IDX stores header integers in big-endian format.
 *
 * Return:
 *   0  : success
 *  -1  : read error
 */
static int read_uint32_be(FILE *file, uint32_t *value)
{
    if (file == NULL || value == NULL) {
        return -1;
    }

    unsigned char bytes[4];

    if (fread(bytes, 1, 4, file) != 4) {
        return -1;
    }

    *value =
        ((uint32_t)bytes[0] << 24) |
        ((uint32_t)bytes[1] << 16) |
        ((uint32_t)bytes[2] << 8)  |
        ((uint32_t)bytes[3]);

    return 0;
}


/* =========================================================
 * 3. READ IMAGE HEADER
 * ========================================================= */

static int read_image_header(
    FILE *file,
    MNISTImageHeader *header
)
{
    if (file == NULL || header == NULL) {
        return MNIST_ERROR_HEADER;
    }

    uint32_t magic;

    if (read_uint32_be(file, &magic) != 0 ||
        read_uint32_be(file, &header->num_images) != 0 ||
        read_uint32_be(file, &header->rows) != 0 ||
        read_uint32_be(file, &header->cols) != 0) {
        return MNIST_ERROR_HEADER;
    }

    if (magic != MNIST_IMAGE_MAGIC) {
        return MNIST_ERROR_HEADER;
    }

    if (header->num_images == 0 ||
        header->rows != MNIST_IMAGE_ROWS ||
        header->cols != MNIST_IMAGE_COLS) {
        return MNIST_ERROR_HEADER;
    }

    return MNIST_SUCCESS;
}


/* =========================================================
 * 4. READ LABEL HEADER
 * ========================================================= */

static int read_label_header(
    FILE *file,
    MNISTLabelHeader *header
)
{
    if (file == NULL || header == NULL) {
        return MNIST_ERROR_HEADER;
    }

    uint32_t magic;

    if (read_uint32_be(file, &magic) != 0 ||
        read_uint32_be(file, &header->num_labels) != 0) {
        return MNIST_ERROR_HEADER;
    }

    if (magic != MNIST_LABEL_MAGIC ||
        header->num_labels == 0) {
        return MNIST_ERROR_HEADER;
    }

    return MNIST_SUCCESS;
}


/* =========================================================
 * 5. LOAD ONE MNIST IMAGE AND ITS LABEL
 * ========================================================= */

/*
 * Load one image and its corresponding label from IDX files.
 *
 * image_path : path to train-images-idx3-ubyte
 * label_path : path to train-labels-idx1-ubyte
 * index      : image index, starting from 0
 * image      : output Tensor pointer
 * label      : output label (0-9)
 *
 * The returned Tensor:
 *   dtype = TENSOR_FLOAT32
 *   shape = [28, 28]
 *   elements = 784
 *
 * Pixel normalization:
 *   normalized_pixel = pixel / 255.0f
 *
 * Caller must release the Tensor using tensor_free().
 */
int mnist_load_image(
    const char *image_path,
    const char *label_path,
    size_t index,
    Tensor **image,
    int *label
)
{
    FILE *image_file = NULL;
    FILE *label_file = NULL;

    Tensor *tensor = NULL;

    unsigned char pixels[MNIST_IMAGE_SIZE];
    unsigned char raw_label;

    MNISTImageHeader image_header;
    MNISTLabelHeader label_header;

    int status = MNIST_ERROR_FILE;

    /* Validate input arguments. */
    if (image == NULL || label == NULL) {
        return MNIST_ERROR_TENSOR;
    }

    *image = NULL;
    *label = -1;

    if (image_path == NULL || label_path == NULL) {
        return MNIST_ERROR_FILE;
    }

    /* Open image file. */
    image_file = fopen(image_path, "rb");

    if (image_file == NULL) {
        status = MNIST_ERROR_FILE;
        goto cleanup;
    }

    /* Open label file. */
    label_file = fopen(label_path, "rb");

    if (label_file == NULL) {
        status = MNIST_ERROR_FILE;
        goto cleanup;
    }

    /* Read and validate image header. */
    status = read_image_header(image_file, &image_header);

    if (status != MNIST_SUCCESS) {
        goto cleanup;
    }

    /* Read and validate label header. */
    status = read_label_header(label_file, &label_header);

    if (status != MNIST_SUCCESS) {
        goto cleanup;
    }

    /* Image count and label count must match. */
    if (image_header.num_images != label_header.num_labels) {
        status = MNIST_ERROR_HEADER;
        goto cleanup;
    }

    /* Validate requested image index. */
    if (index >= image_header.num_images) {
        status = MNIST_ERROR_INDEX;
        goto cleanup;
    }

    /*
     * Calculate image offset:
     *
     * Image header: 16 bytes
     * Each image:   28 * 28 = 784 bytes
     */
    if ((uint64_t)index > (UINT64_MAX - 16ULL) /
                          MNIST_IMAGE_SIZE) {
        status = MNIST_ERROR_FILE;
        goto cleanup;
    }

    uint64_t image_offset =
        16ULL + (uint64_t)index * MNIST_IMAGE_SIZE;

    /*
     * Calculate label offset:
     *
     * Label header: 8 bytes
     * Each label:   1 byte
     */
    if ((uint64_t)index > UINT64_MAX - 8ULL) {
        status = MNIST_ERROR_FILE;
        goto cleanup;
    }

    uint64_t label_offset = 8ULL + (uint64_t)index;

    /* fseek uses long, so check offset before converting. */
    if (image_offset > (uint64_t)LONG_MAX ||
        label_offset > (uint64_t)LONG_MAX) {
        status = MNIST_ERROR_FILE;
        goto cleanup;
    }

    /* Move to the requested image. */
    if (fseek(image_file, (long)image_offset, SEEK_SET) != 0) {
        status = MNIST_ERROR_FILE;
        goto cleanup;
    }

    /* Read exactly 784 pixel bytes. */
    if (fread(pixels, 1, MNIST_IMAGE_SIZE, image_file)
        != MNIST_IMAGE_SIZE) {
        status = MNIST_ERROR_FILE;
        goto cleanup;
    }

    /* Move to the corresponding label. */
    if (fseek(label_file, (long)label_offset, SEEK_SET) != 0) {
        status = MNIST_ERROR_FILE;
        goto cleanup;
    }

    /* Read one label byte. */
    if (fread(&raw_label, 1, 1, label_file) != 1) {
        status = MNIST_ERROR_FILE;
        goto cleanup;
    }

    /* MNIST labels must be in the range 0-9. */
    if (raw_label > 9) {
        status = MNIST_ERROR_LABEL;
        goto cleanup;
    }

    /* Create a FLOAT32 Tensor with shape [28, 28]. */
    int shape[2] = {
        MNIST_IMAGE_ROWS,
        MNIST_IMAGE_COLS
    };

    tensor = tensor_create(
        2,
        shape,
        TENSOR_FLOAT32
    );

    if (tensor == NULL) {
        status = MNIST_ERROR_MEMORY;
        goto cleanup;
    }

    /*
     * Copy pixels into Tensor and normalize.
     *
     * IDX stores pixels in row-major order.
     * Therefore, the original pixel order is preserved.
     */
    float *tensor_data = (float *)tensor->data;

    for (size_t i = 0; i < MNIST_IMAGE_SIZE; i++) {
        tensor_data[i] = (float)pixels[i] / 255.0f;
    }

    /* Return the Tensor and label to the caller. */
    *image = tensor;
    *label = (int)raw_label;

    tensor = NULL;
    status = MNIST_SUCCESS;

cleanup:

    /* Free temporary Tensor if an error occurred. */
    if (tensor != NULL) {
        tensor_free(tensor);
    }

    /* Close opened files. */
    if (image_file != NULL) {
        fclose(image_file);
    }

    if (label_file != NULL) {
        fclose(label_file);
    }

    return status;
}
