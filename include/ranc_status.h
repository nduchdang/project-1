#ifndef RANC_STATUS_H
#define RANC_STATUS_H

/* Ma trang thai dung chung cho moi module. 0 = thanh cong, am = loi. */
typedef enum {
    RANC_OK                  = 0,
    RANC_ERR_ARG             = -1, /* tham so khong hop le (NULL, sai dinh dang) */
    RANC_ERR_RANGE           = -2, /* gia tri / chi so nam ngoai mien cho phep */
    RANC_ERR_CAPACITY        = -3, /* vuot qua dung luong (SRAM, bo nho dong) */
    RANC_ERR_IO              = -4, /* loi doc / ghi file */
    RANC_ERR_NOT_IMPLEMENTED = -5  /* chuc nang chua duoc cai dat */
} ranc_status;

/* Chuoi mo ta ngan gon cho mot ma trang thai. */
const char *ranc_status_str(int status);

#endif
