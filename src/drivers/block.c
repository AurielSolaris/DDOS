#include "block.h"

bool block_read(const struct block_device *device, uint32_t lba, unsigned count, void *buffer)
{
    if (!device || !device->read_sectors || !device->batch_sectors ||
        lba > device->sectors || count > device->sectors - lba)
        return false;
    uint8_t *bytes = buffer;
    while (count) {
        unsigned chunk = device->batch_sectors;
        if (chunk > count)
            chunk = count;
        if (!device->read_sectors(device->unit, lba, chunk, bytes))
            return false;
        lba += chunk;
        count -= chunk;
        bytes += chunk * BLOCK_SECTOR_BYTES;
    }
    return true;
}

bool block_write(const struct block_device *device, uint32_t lba, unsigned count, const void *buffer)
{
    if (!device || !device->write_sectors || !device->batch_sectors ||
        lba > device->sectors || count > device->sectors - lba)
        return false;
    const uint8_t *bytes = buffer;
    while (count) {
        unsigned chunk = device->batch_sectors;
        if (chunk > count)
            chunk = count;
        if (!device->write_sectors(device->unit, lba, chunk, bytes))
            return false;
        lba += chunk;
        count -= chunk;
        bytes += chunk * BLOCK_SECTOR_BYTES;
    }
    return true;
}

bool block_flush(const struct block_device *device)
{
    return device && device->flush && device->flush(device->unit);
}
