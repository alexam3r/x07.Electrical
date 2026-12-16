#pragma once

class OtaService {
public:
    using StartCallback = void (*)(bool isFilesystemUpdate);
    using ErrorCallback = void (*)();

    void begin(StartCallback onStart, ErrorCallback onError);
    void loop(bool wifiConnected);

private:
    bool          started_ = false;
    StartCallback onStart_ = nullptr;
    ErrorCallback onError_ = nullptr;
};
