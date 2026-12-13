
#include "tensor.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <assert.h>

/* =========================================
 * 1. Test Tensor creation
 * ========================================= */

void test_tensor_create(void)
{
    printf("[TEST 1] Tensor creation\n");

    int shape[] = {28, 28};

    Tensor *tensor = tensor_create(
        2,
        shape,
        TENSOR_INT8
    );

    assert(tensor != NULL);
    assert(tensor->ndim == 2);
    assert(tensor->shape[0] == 28);
    assert(tensor->shape[1] == 28);

    printf("  PASS: Tensor created successfully\n");

    tensor_free(tensor);
}


/* =========================================
 * 2. Test number of elements
 * ========================================= */

void test_tensor_num_elements(void)
{
    printf("[TEST 2] Tensor number of elements\n");

    int shape[] = {28, 28};

    Tensor *tensor = tensor_create(
        2,
        shape,
        TENSOR_INT8
    );

    assert(tensor != NULL);
    assert(tensor_num_elements(tensor) == 784);
    assert(tensor->num_elements == 784);

    printf("  PASS: 28 x 28 = 784 elements\n");

    tensor_free(tensor);
}


/* =========================================
 * 3. Test INT8 memory size
 * ========================================= */

void test_tensor_int8(void)
{
    printf("[TEST 3] INT8 memory size\n");

    int shape[] = {28, 28};

    Tensor *tensor = tensor_create(
        2,
        shape,
        TENSOR_INT8
    );

    assert(tensor != NULL);
    assert(tensor_dtype_size(TENSOR_INT8) == 1);
    assert(tensor_num_bytes(tensor) == 784);
    assert(tensor->num_bytes == 784);

    printf("  PASS: INT8 = 784 bytes\n");

    tensor_free(tensor);
}


/* =========================================
 * 4. Test FLOAT32 memory size
 * ========================================= */

void test_tensor_float32(void)
{
    printf("[TEST 4] FLOAT32 memory size\n");

    int shape[] = {28, 28};

    Tensor *tensor = tensor_create(
        2,
        shape,
        TENSOR_FLOAT32
    );

    assert(tensor != NULL);
    assert(tensor_dtype_size(TENSOR_FLOAT32) == 4);
    assert(tensor_num_bytes(tensor) == 3136);
    assert(tensor->num_bytes == 3136);

    printf("  PASS: FLOAT32 = 3136 bytes\n");

    tensor_free(tensor);
}


/* =========================================
 * 5. Test Tensor flatten
 * ========================================= */

void test_tensor_flatten(void)
{
    printf("[TEST 5] Tensor flatten\n");

    int shape[] = {2, 3};

    Tensor *tensor = tensor_create(
        2,
        shape,
        TENSOR_INT8
    );

    assert(tensor != NULL);

    // Ghi du lieu ban dau
    int8_t *data = (int8_t *)tensor->data;

    for (int i = 0; i < 6; i++) {
        data[i] = (int8_t)(i + 1);
    }

    // Flatten Tensor
    int result = tensor_flatten(tensor);

    assert(result == 0);

    // Kiem tra shape moi
    assert(tensor->ndim == 1);
    assert(tensor->shape[0] == 6);

    // Kiem tra thu tu du lieu
    for (int i = 0; i < 6; i++) {
        assert(data[i] == i + 1);
    }

    printf("  PASS: Flatten [2,3] -> [6]\n");
    printf("  PASS: Data order preserved\n");

    tensor_free(tensor);
}


/* =========================================
 * 6. Test invalid shapes
 * ========================================= */

void test_tensor_invalid_shape(void)
{
    printf("[TEST 6] Invalid shape detection\n");

    // Shape co kich thuoc am
    int shape_negative[] = {28, -5};

    Tensor *tensor1 = tensor_create(
        2,
        shape_negative,
        TENSOR_INT8
    );

    assert(tensor1 == NULL);

    // Shape co kich thuoc bang 0
    int shape_zero[] = {28, 0};

    Tensor *tensor2 = tensor_create(
        2,
        shape_zero,
        TENSOR_INT8
    );

    assert(tensor2 == NULL);

    // So chieu vuot gioi han
    int shape_large[] = {1, 2, 3, 4, 5};

    Tensor *tensor3 = tensor_create(
        5,
        shape_large,
        TENSOR_INT8
    );

    assert(tensor3 == NULL);

    // Dtype khong hop le
    int shape_valid[] = {2, 2};

    Tensor *tensor4 = tensor_create(
        2,
        shape_valid,
        (TensorDType)99
    );

    assert(tensor4 == NULL);

    printf("  PASS: Invalid shapes and dtype rejected\n");
}


/* =========================================
 * 7. Test Tensor clone
 * ========================================= */

void test_tensor_clone(void)
{
    printf("[TEST 7] Tensor clone\n");

    int shape[] = {2, 3};

    Tensor *original = tensor_create(
        2,
        shape,
        TENSOR_FLOAT32
    );

    assert(original != NULL);

    float *original_data = (float *)original->data;

    for (int i = 0; i < 6; i++) {
        original_data[i] = (float)(i + 1);
    }

    Tensor *copy = tensor_clone(original);

    assert(copy != NULL);
    assert(copy->num_elements == original->num_elements);
    assert(copy->num_bytes == original->num_bytes);

    float *copy_data = (float *)copy->data;

    for (int i = 0; i < 6; i++) {
        assert(copy_data[i] == original_data[i]);
    }

    // Kiem tra hai Tensor co vung nho doc lap
    assert(copy->data != original->data);

    // Thay doi ban sao
    copy_data[0] = 100.0f;

    assert(original_data[0] == 1.0f);

    printf("  PASS: Clone data correctly\n");
    printf("  PASS: Memory is independent\n");

    tensor_free(original);
    tensor_free(copy);
}


/* =========================================
 * 8. Main test runner
 * ========================================= */

int main(void)
{
    printf("====================================\n");
    printf("       TENSOR UNIT TESTS\n");
    printf("====================================\n\n");

    test_tensor_create();
    test_tensor_num_elements();
    test_tensor_int8();
    test_tensor_float32();
    test_tensor_flatten();
    test_tensor_invalid_shape();
    test_tensor_clone();

    printf("\n====================================\n");
    printf("  ALL TESTS PASSED SUCCESSFULLY!\n");
    printf("====================================\n");

    return 0;
}

