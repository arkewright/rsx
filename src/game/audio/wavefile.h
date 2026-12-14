#pragma once
#include <cstdint>

struct FORMATCHUNK
{
	int32_t chunkID = 0x20746d66; // fmt
	int32_t chunkSize = 0x10;
	int16_t formatTag = 3;
	uint16_t channels;
	uint32_t sampleRate;
	uint32_t avgBytesPerSecond;
	uint16_t blockAlign;
	uint16_t bitsPerSample;
};

struct DATACHUNK
{
	int32_t chunkID = 0x61746164; // data
	int32_t chunkSize;
};

struct WAVEHEADER
{
	int32_t groupID = 0x46464952; // RIFF
	int32_t size;
	int32_t riffType = 0x45564157; // WAVE

	FORMATCHUNK fmt;
	DATACHUNK data;
};
static_assert(sizeof(WAVEHEADER) == 44);
