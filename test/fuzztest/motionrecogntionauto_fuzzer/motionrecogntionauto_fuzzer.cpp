/*
 * Copyright (C) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "motionrecogntionauto_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <securec.h>
#include <fuzzer/FuzzedDataProvider.h>
#include "motion_recognition.h"
#define private public
#include "addcalltoken_fuzzer.h"
#undef private

using namespace OHOS::Telephony;

namespace OHOS {
namespace {
const uint32_t SUBSCRIBE_PICKUP_SENSOR = 0;
const uint32_t UNSUBSCRIBE_PICKUP_SENSOR = 1;
const uint32_t SUBSCRIBE_FLIP_SENSOR = 2;
const uint32_t UNSUBSCRIBE_FLIP_SENSOR = 3;
const uint32_t SUBSCRIBE_CLOSE_TO_EAR_SENSOR = 4;
const uint32_t UNSUBSCRIBE_CLOSE_TO_EAR_SENSOR = 5;
const uint32_t REDUCE_RINGTONE_VOLUME = 6;
const uint32_t MOTION_API_NUMBER = 7;
bool g_isInited = false;

void InitMotionFuzzer()
{
    if (g_isInited) {
        return;
    }
    AddCallTokenFuzzer addCallTokenFuzzer;
    IsServiceInited();
    g_isInited = true;
}

void DoSubscribePickupSensorSequence(FuzzedDataProvider &provider)
{
    MotionRecogntion::SubscribePickupSensor();
    if (provider.ConsumeBool()) {
        MotionRecogntion::SubscribePickupSensor();
    }
    if (provider.ConsumeBool()) {
        MotionRecogntion::UnsubscribePickupSensor();
    }
}

void DoUnsubscribePickupSensorSequence(FuzzedDataProvider &provider)
{
    MotionRecogntion::UnsubscribePickupSensor();
    if (provider.ConsumeBool()) {
        MotionRecogntion::UnsubscribePickupSensor();
        MotionRecogntion::SubscribePickupSensor();
    }
}

void DoSubscribeFlipSensorSequence(FuzzedDataProvider &provider)
{
    MotionRecogntion::SubscribeFlipSensor();
    if (provider.ConsumeBool()) {
        MotionRecogntion::SubscribeFlipSensor();
    }
    if (provider.ConsumeBool()) {
        MotionRecogntion::UnsubscribeFlipSensor();
    }
}

void DoUnsubscribeFlipSensorSequence(FuzzedDataProvider &provider)
{
    MotionRecogntion::UnsubscribeFlipSensor();
    if (provider.ConsumeBool()) {
        MotionRecogntion::UnsubscribeFlipSensor();
        MotionRecogntion::SubscribeFlipSensor();
    }
}

void DoSubscribeCloseToEarSensorSequence(FuzzedDataProvider &provider)
{
    MotionRecogntion::SubscribeCloseToEarSensor();
    if (provider.ConsumeBool()) {
        MotionRecogntion::SubscribeCloseToEarSensor();
    }
    if (provider.ConsumeBool()) {
        MotionRecogntion::UnsubscribeCloseToEarSensor();
    }
}

void DoUnsubscribeCloseToEarSensorSequence(FuzzedDataProvider &provider)
{
    MotionRecogntion::UnsubscribeCloseToEarSensor();
    if (provider.ConsumeBool()) {
        MotionRecogntion::UnsubscribeCloseToEarSensor();
        MotionRecogntion::SubscribeCloseToEarSensor();
    }
}

void DoReduceRingToneVolume(FuzzedDataProvider &provider)
{
    MotionRecogntion::ReduceRingToneVolume();
    if (provider.ConsumeBool()) {
        MotionRecogntion::ReduceRingToneVolume();
    }
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (data == nullptr || size == 0) {
        return 0;
    }
    InitMotionFuzzer();
    FuzzedDataProvider provider(data, size);
    uint32_t action = provider.ConsumeIntegral<uint32_t>() % MOTION_API_NUMBER;
    switch (action) {
        case SUBSCRIBE_PICKUP_SENSOR:
            DoSubscribePickupSensorSequence(provider);
            break;
        case UNSUBSCRIBE_PICKUP_SENSOR:
            DoUnsubscribePickupSensorSequence(provider);
            break;
        case SUBSCRIBE_FLIP_SENSOR:
            DoSubscribeFlipSensorSequence(provider);
            break;
        case UNSUBSCRIBE_FLIP_SENSOR:
            DoUnsubscribeFlipSensorSequence(provider);
            break;
        case SUBSCRIBE_CLOSE_TO_EAR_SENSOR:
            DoSubscribeCloseToEarSensorSequence(provider);
            break;
        case UNSUBSCRIBE_CLOSE_TO_EAR_SENSOR:
            DoUnsubscribeCloseToEarSensorSequence(provider);
            break;
        case REDUCE_RINGTONE_VOLUME:
            DoReduceRingToneVolume(provider);
            break;
        default:
            break;
    }
    return 0;
}
} // namespace OHOS
