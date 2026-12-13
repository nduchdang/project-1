#ifndef TENSOR_H
#define TENSOR_H
#include <stddef.h>
#include <stdbool.h>

/* =========================================
 * 1. Tensor configuration
 * ========================================= */

// So chieu toi da cua Tensor
#define TENSOR_MAX_NDIM 4


/* =========================================
 * 2. Tensor data types
 * ========================================= */

// Cac kieu du lieu duoc Tensor ho tro
typedef enum {
    TENSOR_INT8 = 0,
    TENSOR_FLOAT32 = 1
} TensorDType;


/* =========================================
 * 3. Tensor data structure
 * ========================================= */

typedef struct {
    void *data;                         // Con tro den vung nho du lieu
    int ndim;                           // So chieu cua Tensor
    int shape[TENSOR_MAX_NDIM];         // Kich thuoc tung chieu
    TensorDType dtype;                  // Kieu du lieu
    size_t num_elements;                // Tong so phan tu
    size_t num_bytes;                   // Tong so byte
} Tensor;


/* =========================================
 * 4. Tensor creation
 * ========================================= */

// Tao Tensor voi shape va dtype cho truoc
Tensor *tensor_create(int ndim,
                      const int *shape,
                      TensorDType dtype);

// Tao Tensor va khoi tao tat ca phan tu bang 0
Tensor *tensor_zeros(int ndim,
                     const int *shape,
                     TensorDType dtype);

// Tao ban sao doc lap cua Tensor
Tensor *tensor_clone(const Tensor *src);


/* =========================================
 * 5. Tensor memory management
 * ========================================= */

// Giai phong bo nho Tensor
void tensor_free(Tensor *tensor);


/* =========================================
 * 6. Tensor information
 * ========================================= */

// Tinh tong so phan tu
size_t tensor_num_elements(const Tensor *tensor);

// Tinh tong so byte
size_t tensor_num_bytes(const Tensor *tensor);

// Lay kich thuoc (byte) cua mot phan tu
size_t tensor_dtype_size(TensorDType dtype);


/* =========================================
 * 7. Tensor validation
 * ========================================= */

// Kiem tra Tensor co hop le khong
bool tensor_is_valid(const Tensor *tensor);


/* =========================================
 * 8. Tensor data operations
 * ========================================= */

// Chuyen Tensor nhieu chieu thanh Tensor mot chieu
// Khong thay doi thu tu du lieu
int tensor_flatten(Tensor *tensor);


/* =========================================
 * 9. Tensor debugging
 * ========================================= */

// In shape cua Tensor
void tensor_print_shape(const Tensor *tensor);

#endif // TENSOR_H
