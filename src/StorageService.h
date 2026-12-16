#pragma once

#include "MeterStorageCodec.h"

class StorageService {
public:
    bool begin();
    void end();

    bool load(electrical::MeterPersistData& out);
    bool save(const electrical::MeterPersistData& data);

private:
    bool loadFromPath(const char* path, electrical::MeterPersistData& out);

    bool mounted_ = false;
};
