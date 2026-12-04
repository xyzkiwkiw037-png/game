#include <jni.h>
#include <string>
#include "TscInterpreter.h"

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_startEngine(
        JNIEnv* env, jobject, jstring usrdirPath) {
    const char* path = env->GetStringUTFChars(usrdirPath, nullptr);
    TscInterpreter engine(path);
    bool success = engine.ExecuteFile("Init.tsc");
    env->ReleaseStringUTFChars(usrdirPath, path);

    std::string status = success ? "Init.tsc berhasil dijalankan!" : "Gagal menemukan Init.tsc di USRDIR";
    return env->NewStringUTF(status.c_str());
}
