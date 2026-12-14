#pragma once
#include <game/rtech/cpakfile.h>

// rpak.cpp
void HandleExportBindingForAsset(CAsset* const asset, const bool exportDependencies);
void HandlePakAssetExportList(std::deque<CAsset*> selectedAssets, const bool exportDependencies);
void HandleExportAllPakAssets(std::vector<CGlobalAssetData::AssetLookup_t>* const pakAssets, const bool exportDependencies);
void HandleExportSelectedAssetType(std::vector<CGlobalAssetData::AssetLookup_t> pakAssets, const bool exportDependencies);

// list.cpp
void ExportAssetListCSVToFileStream(std::vector<CGlobalAssetData::AssetLookup_t>* assets, std::ofstream* ofs);
void ExportAssetListTXTToFileStream(std::vector<CGlobalAssetData::AssetLookup_t>* assets, std::ofstream* ofs);
void ExportDependenciesToFileStream_AdjList(std::vector<CGlobalAssetData::AssetLookup_t>* assets, std::ofstream* ofs);
void HandleListExportPakAssets(const RSXWindow handle, std::vector<CGlobalAssetData::AssetLookup_t>* assets);
void HandleListExport(const RSXWindow handle, const std::vector<std::string>& listElements);