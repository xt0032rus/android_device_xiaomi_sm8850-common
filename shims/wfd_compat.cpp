// SPDX-License-Identifier: Apache-2.0

#include <__functional/hash.h>
#include <gui/SurfaceComposerClient.h>

extern "C" void wfd_set_transaction_code_map(void* binder, const void* data)
        __asm__("_ZN7android7BBinder21setTransactionCodeMapEPKNS_19TransactionCodeDataE");

extern "C" void wfd_set_transaction_code_map(void*, const void*) {
    // The older Binder implementation does not consume transaction tracing metadata.
}

extern "C" size_t wfd_hash_memory(const void* data, size_t size)
        __asm__("_ZNSt3__113__hash_memoryEPKvm");

extern "C" size_t wfd_hash_memory(const void* data, size_t size) {
    return std::__murmur2_or_cityhash<size_t>()(data, size);
}

android::sp<android::IBinder> wfd_create_virtual_display(
        const std::string& name, bool secure, bool optimizeForPower,
        const std::string& uniqueId, uid_t ownerUid, float refreshRate)
        __asm__("_ZN7android21SurfaceComposerClient20createVirtualDisplayERKNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEbbS9_jf");

android::sp<android::IBinder> wfd_create_virtual_display(
        const std::string& name, bool secure, bool optimizeForPower,
        const std::string& uniqueId, uid_t, float refreshRate) {
    // This platform's virtual display API has no ownerUid parameter.
    return android::SurfaceComposerClient::createVirtualDisplay(
            name, secure, optimizeForPower, uniqueId, refreshRate);
}
