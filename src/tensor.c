#include "tensor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdint.h>

/* =========================================
 * 1. Internal helper functions
 * ========================================= */

// Kiem tra phep nhan size_t co bi tran so khong
static bool size_multiply_overflow(size_t a, size_t b)
{
    if (a == 0 || b == 0) {
        return false;
    }

    return a > SIZE_MAX / b;
}

/* =========================================
 * 2. Tensor data types
 * ========================================= */

// Tra ve kich thuoc (byte) cua mot phan tu
size_t tensor_dtype_size(TensorDType dtype)
{
    switch (dtype) {
        case TENSOR_INT8:
            return sizeof(int8_t);

        case TENSOR_FLOAT32:
            return sizeof(float);

        default:
            return 0;
    }
}


/* =========================================
 * 3. Tensor information
 * ========================================= */

// Tinh tong so phan tu dua tren shape
size_t tensor_num_elements(const Tensor *tensor)
{
    if (tensor == NULL ||
        tensor->ndim < 1 ||
        tensor->ndim > TENSOR_MAX_NDIM) {
        return 0;
    }

    size_t total = 1;

    for (int i = 0; i < tensor->ndim; i++) {

        if (tensor->shape[i] <= 0) {
            return 0;
        }

        size_t dimension = (size_t)tensor->shape[i];

        if (size_multiply_overflow(total, dimension)) {
            return 0;
        }

        total *= dimension;
    }

    return total;
}


// Tinh tong dung luong bo nho (byte)
size_t tensor_num_bytes(const Tensor *tensor)
{
    if (tensor == NULL) {
        return 0;
    }

    size_t elements = tensor_num_elements(tensor);
    size_t element_size = tensor_dtype_size(tensor->dtype);

    if (elements == 0 || element_size == 0) {
        return 0;
    }

    if (size_multiply_overflow(elements, element_size)) {
        return 0;
    }

    return elements * element_size;
}


/* =========================================
 * 4. Tensor creation
 * ========================================= */

// Tao Tensor voi shape va dtype cho truoc
Tensor *tensor_create(int ndim,
                      const int *shape,
                      TensorDType dtype)
{
    // Kiem tra so chieu
    if (ndim < 1 || ndim > TENSOR_MAX_NDIM) {
        return NULL;
    }

    // Kiem tra shape
    if (shape == NULL) {
        return NULL;
    }

    // Kiem tra dtype
    size_t element_size = tensor_dtype_size(dtype);

    if (element_size == 0) {
        return NULL;
    }

    // Tinh tong so phan tu
    size_t num_elements = 1;

    for (int i = 0; i < ndim; i++) {

        if (shape[i] <= 0) {
            return NULL;
        }

        size_t dimension = (size_t)shape[i];

        if (size_multiply_overflow(num_elements, dimension)) {
            return NULL;
        }

        num_elements *= dimension;
    }

    // Tinh tong so byte
    if (size_multiply_overflow(num_elements, element_size)) {
        return NULL;
    }

    size_t num_bytes = num_elements * element_size;

    // Cap phat bo nho cho Tensor
    Tensor *tensor = malloc(sizeof(Tensor));

    if (tensor == NULL) {
        return NULL;
    }

    // Cap phat bo nho cho data
    tensor->data = malloc(num_bytes);

    if (tensor->data == NULL) {
        free(tensor);
        return NULL;
    }

    // Khoi tao thong tin Tensor
    tensor->ndim = ndim;
    tensor->dtype = dtype;
    tensor->num_elements = num_elements;
    tensor->num_bytes = num_bytes;

    // Sao chep shape
    for (int i = 0; i < TENSOR_MAX_NDIM; i++) {
        tensor->shape[i] = (i < ndim) ? shape[i] : 0;
    }

    return tensor;
}


// Tao Tensor va khoi tao tat ca phan tu bang 0
Tensor *tensor_zeros(int ndim,
                     const int *shape,
                     TensorDType dtype)
{
    Tensor *tensor = tensor_create(ndim, shape, dtype);

    if (tensor == NULL) {
        return NULL;
    }

    memset(tensor->data, 0, tensor->num_bytes);

    return tensor;
}


// Tao ban sao doc lap cua Tensor
Tensor *tensor_clone(const Tensor *src)
{
    if (!tensor_is_valid(src)) {
        return NULL;
    }

    Tensor *copy = tensor_create(
        src->ndim,
        src->shape,
        src->dtype
    );

    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy->data, src->data, src->num_bytes);

    return copy;
}


/* =========================================
 * 5. Tensor memory management
 * ========================================= */

// Giai phong bo nho Tensor
void tensor_free(Tensor *tensor)
{
    if (tensor == NULL) {
        return;
    }

    free(tensor->data);
    tensor->data = NULL;

    free(tensor);
}


/* =========================================
 * 6. Tensor validation
 * ========================================= */

// Kiem tra Tensor co hop le khong
bool tensor_is_valid(const Tensor *tensor)
{
    if (tensor == NULL) {
        return false;
    }

    if (tensor->data == NULL) {
        return false;
    }

    if (tensor->ndim < 1 ||
        tensor->ndim > TENSOR_MAX_NDIM) {
        return false;
    }

    if (tensor_dtype_size(tensor->dtype) == 0) {
        return false;
    }

    size_t elements = tensor_num_elements(tensor);
    size_t bytes = tensor_num_bytes(tensor);

    if (elements == 0 || bytes == 0) {
        return false;
    }

    if (elements != tensor->num_elements) {
        return false;
    }

    if (bytes != tensor->num_bytes) {
        return false;
    }

    return true;
}


/* =========================================
 * 7. Tensor data operations
 * ========================================= */

// Chuyen Tensor nhieu chieu thanh Tensor mot chieu
// Khong thay doi thu tu du lieu
int tensor_flatten(Tensor *tensor)
{
    if (!tensor_is_valid(tensor)) {
        return -1;
    }

    // Neu da la Tensor mot chieu thi khong can thay doi
    if (tensor->ndim == 1) {
        return 0;
    }

    // Shape chi luu kich thuoc bang int
    if (tensor->num_elements > INT_MAX) {
        return -1;
    }

    // Cap nhat metadata
    tensor->ndim = 1;
    tensor->shape[0] = (int)tensor->num_elements;

    // Xoa cac chieu khong con su dung
    for (int i = 1; i < TENSOR_MAX_NDIM; i++) {
        tensor->shape[i] = 0;
    }

    // Data khong bi thay doi
    return 0;
}


/* =========================================
 * 8. Tensor debugging
 * ========================================= */

// In shape cua Tensor
void tensor_print_shape(const Tensor *tensor)
{
    if (!tensor_is_valid(tensor)) {
        printf("Invalid Tensor\n");
        return;
    }

    printf("Shape: [");

    for (int i = 0; i < tensor->ndim; i++) {

        printf("%d", tensor->shape[i]);

        if (i < tensor->ndim - 1) {
            printf(", ");
        }
    }

    printf("]\n");
}
