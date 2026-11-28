/*
 * DMAC CRC engine: CRC-32 and CRC-16 (CCITT) of "123456789" through CRCDATAIN (I/O mode), and CRC-32 of the same
 * bytes as they pass through DMA channel 0 (CRCSRC = channel 0). Results in globals:
 *   crc32_io (0xCBF43926), crc16_io (0x29B1 from 0xFFFF), crc32_dma (0xCBF43926), copied (the DMA copy, 1 = ok).
 */
#include <asf.h>
#include <string.h>

static const uint8_t data[9] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
static uint8_t destination[9];
volatile uint32_t crc32_io, crc16_io, crc32_dma, copied, done;

COMPILER_ALIGNED(16)
DmacDescriptor descriptor SECTION_DMAC_DESCRIPTOR;

static void transfer_done(struct dma_resource *const resource)
{
	(void)resource;
	done = 1;
}

int main(void)
{
	struct dma_crc_config crc;
	struct dma_resource resource;
	struct dma_resource_config resource_config;
	struct dma_descriptor_config descriptor_config;

	system_init();

	/* CRC-32, I/O */
	dma_crc_get_config_defaults(&crc);
	crc.type = CRC_TYPE_32;
	crc.size = CRC_BEAT_SIZE_BYTE;
	dma_crc_io_enable(&crc);
	dma_crc_io_calculation((void *)data, sizeof(data));
	crc32_io = dma_crc_get_checksum();
	dma_crc_disable();

	/* CRC-16 CCITT, I/O, from 0xFFFF */
	crc.type = CRC_TYPE_16;
	dma_crc_io_enable(&crc);
	DMAC->CRCCHKSUM.reg = 0xFFFF;
	dma_crc_io_calculation((void *)data, sizeof(data));
	crc16_io = dma_crc_get_checksum();
	dma_crc_disable();

	/* CRC-32 of a DMA channel's beats */
	dma_get_config_defaults(&resource_config);
	dma_allocate(&resource, &resource_config);
	dma_descriptor_get_config_defaults(&descriptor_config);
	descriptor_config.block_transfer_count = sizeof(data);
	descriptor_config.source_address = (uint32_t)data + sizeof(data);
	descriptor_config.destination_address = (uint32_t)destination + sizeof(data);
	dma_descriptor_create(&descriptor, &descriptor_config);
	dma_add_descriptor(&resource, &descriptor);
	dma_register_callback(&resource, transfer_done, DMA_CALLBACK_TRANSFER_DONE);
	dma_enable_callback(&resource, DMA_CALLBACK_TRANSFER_DONE);
	crc.type = CRC_TYPE_32;
	dma_crc_channel_enable(resource.channel_id, &crc);
	DMAC->CRCCHKSUM.reg = 0xFFFFFFFF;
	dma_start_transfer_job(&resource);
	dma_trigger_transfer(&resource);
	while (!done) {
	}
	DMAC->CRCSTATUS.reg = DMAC_CRCSTATUS_CRCBUSY;
	crc32_dma = DMAC->CRCCHKSUM.reg;
	copied = memcmp(destination, data, sizeof(data)) == 0;

	while (true) {
	}
}
