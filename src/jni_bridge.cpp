#include "graph.h"

#include <jni.h>

#include <memory>
#include <mutex>
#include <unordered_map>

namespace {
using namespace rpdsp_android;

// Opaque IDs prevent late UI or USB callbacks from dereferencing a freed pointer.
std::mutex registryMutex;
std::unordered_map<jlong, std::shared_ptr<AudioEngine>> engines;
jlong nextHandle = 1;

std::shared_ptr<AudioEngine> lookup(jlong handle) {
    std::lock_guard lock(registryMutex);
    const auto it = engines.find(handle);
    return it == engines.end() ? nullptr : it->second;
}
}  // namespace

extern "C" JNIEXPORT jlong JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_createEngine(JNIEnv*, jobject, jint channels) {
    if (channels != 1 && channels != 2) return 0;
    auto engine = std::make_shared<AudioEngine>(EngineConfig{channels}, std::make_unique<ExampleGraph>());
    std::lock_guard lock(registryMutex);
    const auto handle = nextHandle++;
    engines.emplace(handle, std::move(engine));
    return handle;
}

extern "C" JNIEXPORT void JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_destroyEngine(JNIEnv*, jobject, jlong handle) {
    std::lock_guard lock(registryMutex);
    engines.erase(handle);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_start(JNIEnv*, jobject, jlong handle) {
    auto engine = lookup(handle);
    return engine && engine->start();
}

extern "C" JNIEXPORT void JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_stop(JNIEnv*, jobject, jlong handle) {
    if (auto engine = lookup(handle)) engine->stop();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_setParam(JNIEnv*, jobject, jlong handle, jint id, jfloat value) {
    auto engine = lookup(handle);
    return engine && engine->setParam(id, value);
}

extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_getLevels(JNIEnv* env, jobject, jlong handle) {
    auto engine = lookup(handle);
    const auto levels = engine ? engine->getLevels() : Levels{};
    const jfloat values[] = {levels.peak[0], levels.rms[0], levels.peak[1], levels.rms[1]};
    auto result = env->NewFloatArray(4);
    if (result) env->SetFloatArrayRegion(result, 0, 4, values);
    return result;
}

extern "C" JNIEXPORT jlongArray JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_getStats(JNIEnv* env, jobject, jlong handle) {
    auto engine = lookup(handle);
    const auto stats = engine ? engine->getStats() : EngineStats{};
    const jlong values[] = {stats.format.sampleRate, stats.format.framesPerBurst, stats.xruns,
                            static_cast<jlong>(stats.blocks), stats.latencyUs,
                            static_cast<jlong>(stats.transport), stats.recoveries};
    auto result = env->NewLongArray(7);
    if (result) env->SetLongArrayRegion(result, 0, 7, values);
    return result;
}

namespace {
bool sendBytes(JNIEnv* env, jlong handle, jbyteArray bytes, bool keyboard) {
    auto engine = lookup(handle);
    if (!engine || !bytes) return false;
    const auto count = env->GetArrayLength(bytes);
    auto* data = env->GetByteArrayElements(bytes, nullptr);
    if (!data) return false;
    const auto* payload = reinterpret_cast<const uint8_t*>(data);
    const bool ok = keyboard ? engine->sendKeyboard(payload, count) : engine->sendMidi(payload, count);
    env->ReleaseByteArrayElements(bytes, data, JNI_ABORT);
    return ok;
}
}  // namespace

extern "C" JNIEXPORT jboolean JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_sendMidi(JNIEnv* env, jobject, jlong handle, jbyteArray bytes) {
    return sendBytes(env, handle, bytes, false);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_sendKeyboard(JNIEnv* env, jobject, jlong handle, jbyteArray bytes) {
    return sendBytes(env, handle, bytes, true);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_icalchemy_rpdsp_NativeBridge_sendUmp(JNIEnv* env, jobject, jlong handle, jintArray words) {
    auto engine = lookup(handle);
    if (!engine || !words) return false;
    const auto count = env->GetArrayLength(words);
    auto* data = env->GetIntArrayElements(words, nullptr);
    if (!data) return false;
    const bool ok = engine->sendUmp(reinterpret_cast<const uint32_t*>(data), count);
    env->ReleaseIntArrayElements(words, data, JNI_ABORT);
    return ok;
}
