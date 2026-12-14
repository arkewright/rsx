#include "pch.h"
#include <game/audio/miles.h>

#if !defined(MILES_NO_RADAUDIO)
#include <game/rtech/utils/utils.h>
#include <rada_decode.h>

#define min(a,b) a < b ? a : b

bool ASI_stream_parse_metadata(const char* buffer, size_t dataSize, uint16_t* outChannels, uint32_t* outSampleRate, uint32_t* outFrameCount, int* outDecoderInfo, uint32_t* outMemNeededToOpen)
{
	const RadAFileHeader* header = RadAGetFileHeader(reinterpret_cast<const uint8_t*>(buffer), dataSize);

	if (!header)
		return false;

	uint32_t sizeToOpen = 0;

	if (RadAGetMemoryNeededToOpen(reinterpret_cast<const uint8_t*>(buffer), dataSize, &sizeToOpen))
		return false;

	if (header->frame_count > UINT32_MAX
		|| header->file_size > UINT32_MAX)
		return false;

	uint32_t sampleRate = 0;
	switch (header->sample_rate)
	{
	case ERadASampleRate::Rate_24000:
		sampleRate = 24000;
		break;
	case ERadASampleRate::Rate_32000:
		sampleRate = 32000;
		break;
	case ERadASampleRate::Rate_44100:
		sampleRate = 44100;
		break;
	case ERadASampleRate::Rate_48000:
		sampleRate = 48000;
		break;
	}

	*outChannels = header->channels;
	*outSampleRate = sampleRate;
	*outFrameCount = static_cast<uint32_t>(header->frame_count);

	outDecoderInfo[0] = sizeToOpen; // container data size required to open the decoder stream
	outDecoderInfo[1] = header->max_block_size;
	outDecoderInfo[2] = RadADecodeBlock_MaxOutputFrames; // max number of samples per decode
	outDecoderInfo[3] = 2; // decode format, 0 - pcm, 2 - 32bit float

	if (outMemNeededToOpen)
		*outMemNeededToOpen = sizeToOpen;

	return true;
}

uint8_t ASI_open_stream(RadAContainer* container, size_t* pContainerSize, ASI_read_stream_f readFunc, void* streamUserData)
{
	char* headerBuffer = new char[sizeof(RadAFileHeader)];

	if (readFunc(headerBuffer, sizeof(RadAFileHeader), streamUserData) != sizeof(RadAFileHeader))
		return 0;

	const RadAFileHeader* header = RadAGetFileHeader(reinterpret_cast<const uint8_t*>(headerBuffer), sizeof(RadAFileHeader));

	if (!header)
		return 0;

	const size_t v11 = RadAGetBytesToOpen(header);

	if (v11 == 0 || v11 < sizeof(RadAFileHeader))
		return 0;


	char* fileBuffer = new char[v11];
	memcpy(fileBuffer, headerBuffer, sizeof(RadAFileHeader));

	header = reinterpret_cast<RadAFileHeader*>(fileBuffer);
	delete[] headerBuffer;

	if (readFunc(fileBuffer + sizeof(RadAFileHeader), static_cast<uint32_t>(v11 - sizeof(RadAFileHeader)), streamUserData) != v11 - sizeof(RadAFileHeader))
	{
		delete[] fileBuffer;
		return 0;
	}

	if (!RadAOpenDecoder(reinterpret_cast<const uint8_t*>(fileBuffer), v11, container, *pContainerSize))
	{
		delete[] fileBuffer;
		return 0;
	}

	if (header->seek_table_entry_count != 0)
	{
		delete[] fileBuffer;
		return 2;
	}
	else
		return 1;
}

void ASI_notify_seek(void* container)
{
	RadANotifySeek(reinterpret_cast<RadAContainer*>(container));
}

size_t ASI_stream_seek_to_frame(RadAContainer* container, size_t targetFrame, size_t* outFrameAtLocation, uint32_t* a4)
{
	const RadAFileHeader* header = RadAGetFileHeaderFromContainer(container);

	if (header->seek_table_entry_count == 0)
		return 0;

	size_t frameAtLocation = 0;
	size_t frameBlockSize = 0;
	const size_t res = RadASeekTableLookup(container, targetFrame, &frameAtLocation, &frameBlockSize);

	if (res == 0)
		return 0;

	if (frameAtLocation > UINT32_MAX)
		return 0;

	if (frameBlockSize > INT32_MAX)
		return 0;

	if (outFrameAtLocation)
		*outFrameAtLocation = frameAtLocation;

	if (a4)
	{
		if (targetFrame == -1)
			*a4 = static_cast<uint32_t>(header->file_size - res);
		else
			*a4 = static_cast<uint32_t>(frameBlockSize);
	}

	return res;
}

size_t ASI_stream_direct_seek(const char* fileBuffer, size_t fileSize, size_t targetFrame, size_t* outFrameAtLocation, size_t* a5)
{
	size_t frameAtLocation = 0;
	size_t frameBlockSize = 0;
	const size_t res = RadADirectSeekTableLookup(reinterpret_cast<const uint8_t*>(fileBuffer), fileSize, targetFrame, &frameAtLocation, &frameBlockSize);

	if (res == 0)
		return 0;

	if (frameAtLocation > UINT32_MAX)
		return 0;

	if (frameBlockSize > INT32_MAX)
		return 0;

	*outFrameAtLocation = frameAtLocation;
	*a5 = frameBlockSize;

	return res;
}

void ASI_decode_block(RadAContainer* container, const char* inputBuffer, size_t inputBufferLen, char* outputBuffer, size_t outputBufferLen, uint32_t* outInputBytesUsed, uint32_t* outFramesDecoded)
{
	RadAExamineBlockResult res = RadAExamineBlock(container, reinterpret_cast<const uint8_t*>(inputBuffer), inputBufferLen, 0);

	// Handle unsuccessful results
	switch (res)
	{
	case RadAExamineBlockResult::Incomplete:
	{
		*outInputBytesUsed = 0;
		*outFramesDecoded = 0;
		return;
	}
	case RadAExamineBlockResult::Invalid:
	{
		*outInputBytesUsed = static_cast<uint32_t>(min(inputBufferLen, 4));
		*outFramesDecoded = 0;
		return;
	}
	}

	const RadAFileHeader* header = RadAGetFileHeaderFromContainer(container);

	const size_t numOutputFloatsPerChannel = outputBufferLen / (4ull * header->channels);

	size_t consumedBytes = 0;

	short numFramesDecoded = RadADecodeBlock(container, reinterpret_cast<const uint8_t*>(inputBuffer), inputBufferLen, reinterpret_cast<float*>(outputBuffer), numOutputFloatsPerChannel, &consumedBytes);

	if (numFramesDecoded == -1)
	{
		*outInputBytesUsed = 0;
		*outFramesDecoded = 0;
		return;
	}

	// Error
	if (numFramesDecoded == -2)
	{
		*outInputBytesUsed = static_cast<uint32_t>(min(inputBufferLen, 4));
		*outFramesDecoded = 0;
		return;
	}

	*outInputBytesUsed = static_cast<uint32_t>(consumedBytes);
	*outFramesDecoded = numFramesDecoded;
}

void ASI_get_block_size(RadAContainer* container, const char* inputBuffer, size_t inputBufferLen, uint32_t* a4, uint32_t* blockSize, uint32_t* a6)
{
	uint32_t bufferSizeNeeded = 0;
	RadAExamineBlockResult res = RadAExamineBlock(container, reinterpret_cast<const uint8_t*>(inputBuffer), inputBufferLen, &bufferSizeNeeded);

	if (res == RadAExamineBlockResult::Invalid)
	{
		*a4 = 0;
		*blockSize = 0xFFFF;
		*a6 = 0;
	}
	else if (res == RadAExamineBlockResult::Incomplete || res == RadAExamineBlockResult::Valid)
	{
		*a4 = 0;
		*blockSize = bufferSizeNeeded;
		*a6 = 9;
	}
}

MilesASIDecoder_t* GetRadAudioDecoder()
{
	MilesASIDecoder_t* radAudio = new MilesASIDecoder_t;

	memset(radAudio, 0, sizeof(MilesASIDecoder_t));

	radAudio->unk0 = 1;
	radAudio->decoderType = MILES_DECODER_RADA;
	radAudio->ASI_stream_parse_metadata = reinterpret_cast<void*>(&ASI_stream_parse_metadata);
	radAudio->ASI_open_stream = reinterpret_cast<void*>(&ASI_open_stream);
	radAudio->ASI_notify_seek = reinterpret_cast<void*>(&ASI_notify_seek);
	radAudio->ASI_stream_seek_to_frame = reinterpret_cast<void*>(&ASI_stream_seek_to_frame);
	radAudio->ASI_stream_seek_direct = reinterpret_cast<void*>(&ASI_stream_direct_seek);
	radAudio->ASI_decode_block = reinterpret_cast<void*>(&ASI_decode_block);
	radAudio->ASI_get_block_size = reinterpret_cast<void*>(&ASI_get_block_size);

	return radAudio;
}

#undef min

#else
// Stub

MilesASIDecoder_t* GetRadAudioDecoder()
{
	return nullptr;
}
#endif