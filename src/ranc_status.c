#include "ranc_status.h"

const char *ranc_status_str(int status)
{
    switch (status) {
    case RANC_OK:                  return "ok";
    case RANC_ERR_ARG:             return "invalid argument";
    case RANC_ERR_RANGE:           return "out of range";
    case RANC_ERR_CAPACITY:        return "capacity exceeded";
    case RANC_ERR_IO:              return "I/O error";
    case RANC_ERR_NOT_IMPLEMENTED: return "not implemented";
    default:                       return "unknown error";
    }
}
