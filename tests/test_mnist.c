
#include "mnist.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>

#define TRAIN_IMAGES "data/mnist/train-images-idx3-ubyte"
#define TRAIN_LABELS "data/mnist/train-labels-idx1-ubyte"

#define TEST_IMAGES "data/mnist/t10k-images-idx3-ubyte"
#define TEST_LABELS "data/mnist/t10k-labels-idx1-ubyte"

#define TRAIN_COUNT 60000
#define TEST_COUNT 10000

static int tests_passed = 0;
static int tests_failed = 0;

static void check(int condition, const char *message)
{
    if (condition) {
        printf("[PASS] %s\n", message);
        tests_passed++;
    } else {
        printf("[FAIL] %s\n", message);
        tests_failed++;
    }
}

/* Read original pixel and label directly from IDX files. */
static int read_original_data(
    const char *image_path,
    const char *label_path,
    size_t index,
    unsigned char *pixels,
    unsigned char *label
)
{
    FILE *image_file = fopen(image_path, "rb");
    FILE *label_file = fopen(label_path, "rb");

    if (image_file == NULL || label_file == NULL) {
        if (image_file) fclose(image_file);
        if (label_file) fclose(label_file);
        return 0;
    }

    long image_offset = 16L + (long)index * MNIST_IMAGE_SIZE;
    long label_offset = 8L + (long)index;

    int ok =
        fseek(image_file, image_offset, SEEK_SET) == 0 &&
        fread(pixels, 1, MNIST_IMAGE_SIZE, image_file)
            == MNIST_IMAGE_SIZE &&
        fseek(label_file, label_offset, SEEK_SET) == 0 &&
        fread(label, 1, 1, label_file) == 1;

    fclose(image_file);
    fclose(label_file);

    return ok;
}

/* Test one real image from MNIST. */
static void test_real_image(
    const char *image_path,
    const char *label_path,
    size_t index,
    const char *description
)
{
    Tensor *image = NULL;
    int label = -1;

    int status = mnist_load_image(
        image_path,
        label_path,
        index,
        &image,
        &label
    );

    if (status != MNIST_SUCCESS) {
        printf("[FAIL] %s: mnist_load_image returned %d\n",
               description, status);
        tests_failed++;
        return;
    }

    check(image != NULL, "Tensor is not NULL");

    if (image == NULL) {
        return;
    }

    check(image->ndim == 2, "Tensor has 2 dimensions");
    check(image->shape[0] == 28 &&
          image->shape[1] == 28,
          "Tensor shape is [28, 28]");

    check(image->dtype == TENSOR_FLOAT32,
          "Tensor dtype is FLOAT32");

    check(image->num_elements == 784,
          "Tensor contains 784 elements");

    check(image->num_bytes == 784 * sizeof(float),
          "Tensor occupies 3136 bytes");

    check(label >= 0 && label <= 9,
          "Label is in range 0-9");

    /* Compare normalized Tensor against original IDX pixels. */
    unsigned char original_pixels[MNIST_IMAGE_SIZE];
    unsigned char original_label = 255;

    int read_ok = read_original_data(
        image_path,
        label_path,
        index,
        original_pixels,
        &original_label
    );

    check(read_ok, "Original IDX data can be read");

    if (read_ok) {
        check(label == (int)original_label,
              "Label matches original IDX file");

        float *data = (float *)image->data;

        int pixels_match = 1;

        for (size_t i = 0; i < MNIST_IMAGE_SIZE; i++) {
            float expected =
                (float)original_pixels[i] / 255.0f;

            if (fabsf(data[i] - expected) > 1e-6f) {
                pixels_match = 0;
                break;
            }
        }

        check(pixels_match,
              "All 784 pixels match normalized IDX data");

        check(data[0] >= 0.0f && data[0] <= 1.0f,
              "First pixel is normalized to [0,1]");

        check(data[783] >= 0.0f && data[783] <= 1.0f,
              "Last pixel is normalized to [0,1]");
    }

    tensor_free(image);
}

/* Test invalid image index. */
static void test_invalid_index(void)
{
    Tensor *image = NULL;
    int label = -1;

    int status = mnist_load_image(
        TRAIN_IMAGES,
        TRAIN_LABELS,
        TRAIN_COUNT,
        &image,
        &label
    );

    check(status == MNIST_ERROR_INDEX,
          "Reject index equal to image count");

    check(image == NULL,
          "No Tensor returned for invalid index");

    tensor_free(image);
}

/* Test missing file. */
static void test_missing_file(void)
{
    Tensor *image = NULL;
    int label = -1;

    int status = mnist_load_image(
        "data/mnist/not-found.idx",
        TRAIN_LABELS,
        0,
        &image,
        &label
    );

    check(status == MNIST_ERROR_FILE,
          "Reject missing image file");

    check(image == NULL,
          "No Tensor returned when file is missing");

    tensor_free(image);
}

int main(void)
{
    printf("====================================\n");
    printf("       REAL MNIST DATASET TEST\n");
    printf("====================================\n\n");

    {
        FILE *probe = fopen(TRAIN_IMAGES, "rb");
        if (probe == NULL) {
            printf("  SKIP: khong thay %s\n", TRAIN_IMAGES);
            return 0;
        }
        fclose(probe);
    }

    printf("---- TRAIN DATASET ----\n");

    test_real_image(
        TRAIN_IMAGES, TRAIN_LABELS,
        0, "First training image"
    );

    test_real_image(
        TRAIN_IMAGES, TRAIN_LABELS,
        30000, "Middle training image"
    );

    test_real_image(
        TRAIN_IMAGES, TRAIN_LABELS,
        59999, "Last training image"
    );

    printf("\n---- TEST DATASET ----\n");

    test_real_image(
        TEST_IMAGES, TEST_LABELS,
        0, "First test image"
    );

    test_real_image(
        TEST_IMAGES, TEST_LABELS,
        9999, "Last test image"
    );

    printf("\n---- ERROR HANDLING ----\n");

    test_invalid_index();
    test_missing_file();

    printf("\n====================================\n");
    printf("             SUMMARY\n");
    printf("====================================\n");

    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);
    printf("Total : %d\n", tests_passed + tests_failed);

    if (tests_failed == 0) {
        printf("\nALL TESTS PASSED!\n");
        return 0;
    }

    printf("\nSOME TESTS FAILED!\n");
    return 1;
}
