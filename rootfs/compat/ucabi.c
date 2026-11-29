#include "ucabi.h"

#include <stddef.h>
#include <string.h>

/* CRC-32/ISO-HDLC: poly 0xEDB88320, init/final 0xFFFFFFFF. Python zlib.crc32
   ile birebir ayni sonucu verir; test tarafi bu sayede bagnimsiz kalir. */
unsigned int ucabi_crc32(const void *data, unsigned long len)
{
    const unsigned char *p = (const unsigned char *)data;
    unsigned int crc = 0xFFFFFFFFU;
    unsigned long i;
    int b;

    for (i = 0; i < len; i++)
    {
        crc ^= p[i];
        for (b = 0; b < 8; b++)
        {
            unsigned int mask = (unsigned int)-(int)(crc & 1U);
            crc = (crc >> 1) ^ (0xEDB88320U & mask);
        }
    }
    return ~crc;
}

void ucabi_req_encode(unsigned char *buf, const struct ucabi_req *r)
{
    struct ucabi_req tmp = *r;
    tmp.crc = 0;
    memcpy(buf, &tmp, sizeof(tmp));
    tmp.crc = ucabi_crc32(buf, UCABI_REQ_SIZE - 4U);
    memcpy(buf, &tmp, sizeof(tmp));
}

int ucabi_req_decode(const unsigned char *buf, struct ucabi_req *r)
{
    unsigned char tmp[UCABI_REQ_SIZE];
    unsigned int got;

    memcpy(tmp, buf, UCABI_REQ_SIZE);
    got = *(unsigned int *)(void *)(tmp + offsetof(struct ucabi_req, crc));
    memset(tmp + offsetof(struct ucabi_req, crc), 0, 4);
    if (got != ucabi_crc32(tmp, UCABI_REQ_SIZE - 4U))
    {
        return -1;
    }
    memcpy(r, tmp, UCABI_REQ_SIZE);
    return 0;
}

void ucabi_resp_encode(unsigned char *buf, const struct ucabi_resp *r)
{
    struct ucabi_resp tmp = *r;
    tmp.crc = 0;
    memcpy(buf, &tmp, sizeof(tmp));
    tmp.crc = ucabi_crc32(buf, UCABI_RESP_SIZE - 4U);
    memcpy(buf, &tmp, sizeof(tmp));
}

int ucabi_resp_decode(const unsigned char *buf, struct ucabi_resp *r)
{
    unsigned char tmp[UCABI_RESP_SIZE];
    unsigned int got;

    memcpy(tmp, buf, UCABI_RESP_SIZE);
    got = *(unsigned int *)(void *)(tmp + offsetof(struct ucabi_resp, crc));
    memset(tmp + offsetof(struct ucabi_resp, crc), 0, 4);
    if (got != ucabi_crc32(tmp, UCABI_RESP_SIZE - 4U))
    {
        return -1;
    }
    memcpy(r, tmp, UCABI_RESP_SIZE);
    return 0;
}
