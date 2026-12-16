/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include <chrono>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#define private public
#define protected public

#include "gtest/gtest.h"

#include "call_manager_errors.h"
#include "call_manager_info.h"
#include "call_object_manager.h"
#include "call_status_manager.h"
#include "cs_call.h"
#include "voip_call.h"

namespace OHOS {
namespace Telephony {
using namespace testing::ext;
namespace {
constexpr int32_t TEST_SLOT_ID = 0;
constexpr int32_t TEST_PHONE_INDEX = 0;
constexpr int32_t TEST_CS_INDEX = 5;
constexpr int32_t TEST_TRANSIENT_INDEX = 1;
constexpr int32_t TEST_OTHER_INDEX = 2;
constexpr char TEST_VOIP_CALL_ID[] = "transient-voip-1";
constexpr char TEST_VOIP_BUNDLE[] = "com.transient.test";
constexpr int32_t TEST_VOIP_UID = 100;
} // namespace

class TransientCallTest : public testing::Test {
public:
    static void SetUpTestCase() {}
    static void TearDownTestCase() {}

    void SetUp() override
    {
        CallObjectManager::callObjectPtrList_.clear();
        callStatusManagerPtr_ = std::make_shared<CallStatusManager>();
        ClearPending();
    }

    void TearDown() override
    {
        ClearPending();
        CallObjectManager::callObjectPtrList_.clear();
        callStatusManagerPtr_.reset();
    }

    void ClearPending()
    {
        if (callStatusManagerPtr_ == nullptr) {
            return;
        }
        std::lock_guard<ffrt::mutex> lock(callStatusManagerPtr_->transientPendingIncomingMtx_);
        callStatusManagerPtr_->transientPendingIncomingCalls_.clear();
        callStatusManagerPtr_->transientReplayScheduled_ = false;
    }

    size_t PendingSize()
    {
        std::lock_guard<ffrt::mutex> lock(callStatusManagerPtr_->transientPendingIncomingMtx_);
        return callStatusManagerPtr_->transientPendingIncomingCalls_.size();
    }

    static int64_t NowMs()
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    sptr<CallBase> AddCSCall(TelCallState state, int32_t index, int32_t slotId = TEST_SLOT_ID)
    {
        DialParaInfo para;
        para.accountId = slotId;
        para.callType = CallType::TYPE_CS;
        sptr<CallBase> call = new CSCall(para);
        call->SetCallType(CallType::TYPE_CS);
        call->SetCallIndex(index);
        call->SetSlotId(slotId);
        call->SetTelCallState(state);
        CallObjectManager::callObjectPtrList_.push_back(call);
        return call;
    }

    sptr<CallBase> AddVoipCall(const std::string &voipCallId, const std::string &bundleName,
        int32_t uid, TelCallState state)
    {
        DialParaInfo para;
        para.callType = CallType::TYPE_VOIP;
        para.voipCallInfo.voipCallId = voipCallId;
        para.voipCallInfo.voipBundleName = bundleName;
        para.voipCallInfo.uid = uid;
        sptr<CallBase> call = new VoIPCall(para);
        call->SetCallType(CallType::TYPE_VOIP);
        call->SetTelCallState(state);
        CallObjectManager::callObjectPtrList_.push_back(call);
        return call;
    }

    static void FillCsInfo(CallDetailInfo &info, TelCallState state, int32_t index, int32_t slotId = TEST_SLOT_ID)
    {
        info.callType = CallType::TYPE_CS;
        info.state = state;
        info.index = index;
        info.accountId = slotId;
        info.phoneIndex = TEST_PHONE_INDEX;
    }

    static void FillVoipInfo(CallDetailInfo &info, TelCallState state, const std::string &voipCallId)
    {
        info.callType = CallType::TYPE_VOIP;
        info.state = state;
        info.voipCallInfo.voipCallId = voipCallId;
        info.voipCallInfo.voipBundleName = TEST_VOIP_BUNDLE;
        info.voipCallInfo.uid = TEST_VOIP_UID;
    }

    void PushPending(const CallDetailInfo &info, int64_t cachedTimeMs)
    {
        std::lock_guard<ffrt::mutex> lock(callStatusManagerPtr_->transientPendingIncomingMtx_);
        CallStatusManager::TransientPendingIncomingCall cached;
        cached.info = info;
        cached.cachedTimeMs = cachedTimeMs;
        callStatusManagerPtr_->transientPendingIncomingCalls_.push_back(cached);
    }

    std::shared_ptr<CallStatusManager> callStatusManagerPtr_ = nullptr;
};

/**
 * @tc.number   Telephony_TransientIntercept_001_NonIncomingState
 * @tc.name     非来电/等待状态不触发瞬态拦截
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_001_NonIncomingState, Function | MediumTest | Level1)
{
    AddCSCall(TelCallState::CALL_STATUS_DIALING, TEST_TRANSIENT_INDEX);
    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_ACTIVE, TEST_OTHER_INDEX);
    EXPECT_FALSE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
    EXPECT_EQ(PendingSize(), 0U);
}

/**
 * @tc.number   Telephony_TransientIntercept_002_NoTransientCall
 * @tc.name     无瞬态通话在场时不拦截来电
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_002_NoTransientCall, Function | MediumTest | Level1)
{
    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    EXPECT_FALSE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
    EXPECT_EQ(PendingSize(), 0U);
}

/**
 * @tc.number   Telephony_TransientIntercept_003_EachTransientState
 * @tc.name     每种瞬态通话在场时来电均被缓存
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_003_EachTransientState, Function | MediumTest | Level1)
{
    std::vector<TelCallState> transientStates = {
        TelCallState::CALL_STATUS_DIALING,
        TelCallState::CALL_STATUS_ALERTING,
        TelCallState::CALL_STATUS_INCOMING,
        TelCallState::CALL_STATUS_WAITING,
    };
    for (auto state : transientStates) {
        CallObjectManager::callObjectPtrList_.clear();
        ClearPending();
        AddCSCall(state, TEST_TRANSIENT_INDEX);
        CallDetailInfo info;
        FillCsInfo(info, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
        EXPECT_TRUE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
        EXPECT_EQ(PendingSize(), 1U);
    }
}

/**
 * @tc.number   Telephony_TransientIntercept_004_ExistingCallFound
 * @tc.name     上报已存在通话对象时不拦截
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_004_ExistingCallFound, Function | MediumTest | Level1)
{
    AddCSCall(TelCallState::CALL_STATUS_DIALING, TEST_CS_INDEX);
    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_INCOMING, TEST_CS_INDEX);
    EXPECT_FALSE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
    EXPECT_EQ(PendingSize(), 0U);
}

/**
 * @tc.number   Telephony_TransientIntercept_005_DuplicateRefresh
 * @tc.name     同一来电重复上报刷新缓存而不重复入队
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_005_DuplicateRefresh, Function | MediumTest | Level1)
{
    AddCSCall(TelCallState::CALL_STATUS_DIALING, TEST_TRANSIENT_INDEX);
    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    EXPECT_TRUE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
    EXPECT_EQ(PendingSize(), 1U);

    info.state = TelCallState::CALL_STATUS_WAITING;
    EXPECT_TRUE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
    EXPECT_EQ(PendingSize(), 1U);
    std::lock_guard<ffrt::mutex> lock(callStatusManagerPtr_->transientPendingIncomingMtx_);
    ASSERT_EQ(callStatusManagerPtr_->transientPendingIncomingCalls_.size(), 1U);
    EXPECT_EQ(callStatusManagerPtr_->transientPendingIncomingCalls_.front().info.state,
        TelCallState::CALL_STATUS_WAITING);
}

/**
 * @tc.number   Telephony_TransientIntercept_006_DifferentPendingAppend
 * @tc.name     不同来电分别缓存
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_006_DifferentPendingAppend, Function | MediumTest | Level1)
{
    AddCSCall(TelCallState::CALL_STATUS_DIALING, TEST_TRANSIENT_INDEX);
    CallDetailInfo first;
    FillCsInfo(first, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    EXPECT_TRUE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(first));
    EXPECT_EQ(PendingSize(), 1U);

    CallDetailInfo second;
    FillCsInfo(second, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX + 1);
    EXPECT_TRUE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(second));
    EXPECT_EQ(PendingSize(), 2U);
}

/**
 * @tc.number   Telephony_TransientIntercept_007_ExpiredPendingRemoved
 * @tc.name     过期缓存项在拦截时被清理
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_007_ExpiredPendingRemoved, Function | MediumTest | Level1)
{
    AddCSCall(TelCallState::CALL_STATUS_DIALING, TEST_TRANSIENT_INDEX);
    CallDetailInfo expiredInfo;
    FillCsInfo(expiredInfo, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    PushPending(expiredInfo, NowMs() - TRANSIENT_PENDING_INCOMING_CALL_EXPIRE_MS - 1000);

    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX + 1);
    EXPECT_TRUE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
    EXPECT_EQ(PendingSize(), 1U);
    std::lock_guard<ffrt::mutex> lock(callStatusManagerPtr_->transientPendingIncomingMtx_);
    ASSERT_EQ(callStatusManagerPtr_->transientPendingIncomingCalls_.size(), 1U);
    EXPECT_EQ(callStatusManagerPtr_->transientPendingIncomingCalls_.front().info.index, TEST_OTHER_INDEX + 1);
}

/**
 * @tc.number   Telephony_TransientIntercept_008_MaxPendingDropped
 * @tc.name     缓存达到上限后丢弃新来电
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_008_MaxPendingDropped, Function | MediumTest | Level1)
{
    AddCSCall(TelCallState::CALL_STATUS_DIALING, TEST_TRANSIENT_INDEX);
    for (int32_t i = 0; i < MAX_TRANSIENT_PENDING_INCOMING_CALLS; ++i) {
        CallDetailInfo cached;
        FillCsInfo(cached, TelCallState::CALL_STATUS_INCOMING, 1000 + i);
        PushPending(cached, NowMs());
    }
    ASSERT_EQ(PendingSize(), static_cast<size_t>(MAX_TRANSIENT_PENDING_INCOMING_CALLS));

    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_INCOMING, 2000);
    EXPECT_TRUE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
    EXPECT_EQ(PendingSize(), static_cast<size_t>(MAX_TRANSIENT_PENDING_INCOMING_CALLS));
}

/**
 * @tc.number   Telephony_TransientIntercept_009_VoipNoMatch
 * @tc.name     VoIP来电无匹配对象时缓存
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_009_VoipNoMatch, Function | MediumTest | Level1)
{
    AddCSCall(TelCallState::CALL_STATUS_DIALING, TEST_TRANSIENT_INDEX);
    CallDetailInfo info;
    FillVoipInfo(info, TelCallState::CALL_STATUS_INCOMING, TEST_VOIP_CALL_ID);
    EXPECT_TRUE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
    EXPECT_EQ(PendingSize(), 1U);
}

/**
 * @tc.number   Telephony_TransientIntercept_010_VoipMatch
 * @tc.name     VoIP来电存在匹配对象时不拦截
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIntercept_010_VoipMatch, Function | MediumTest | Level1)
{
    AddVoipCall(TEST_VOIP_CALL_ID, TEST_VOIP_BUNDLE, TEST_VOIP_UID, TelCallState::CALL_STATUS_DIALING);
    CallDetailInfo info;
    FillVoipInfo(info, TelCallState::CALL_STATUS_INCOMING, TEST_VOIP_CALL_ID);
    EXPECT_FALSE(callStatusManagerPtr_->InterceptIncomingCallWhileTransientCallExist(info));
    EXPECT_EQ(PendingSize(), 0U);
}

/**
 * @tc.number   Telephony_TransientRemove_001_RemovesMatching
 * @tc.name     移除匹配的缓存来电
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientRemove_001_RemovesMatching, Function | MediumTest | Level1)
{
    CallDetailInfo first;
    FillCsInfo(first, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    CallDetailInfo second;
    FillCsInfo(second, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX + 1);
    PushPending(first, NowMs());
    PushPending(second, NowMs());
    ASSERT_EQ(PendingSize(), 2U);

    callStatusManagerPtr_->RemoveTransientPendingIncomingCall(first);
    EXPECT_EQ(PendingSize(), 1U);
    std::lock_guard<ffrt::mutex> lock(callStatusManagerPtr_->transientPendingIncomingMtx_);
    ASSERT_EQ(callStatusManagerPtr_->transientPendingIncomingCalls_.size(), 1U);
    EXPECT_EQ(callStatusManagerPtr_->transientPendingIncomingCalls_.front().info.index, TEST_OTHER_INDEX + 1);
}

/**
 * @tc.number   Telephony_TransientReplay_001_TransientCallPresent
 * @tc.name     仍有瞬态通话在场时不重放
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientReplay_001_TransientCallPresent, Function | MediumTest | Level1)
{
    std::vector<TelCallState> transientStates = {
        TelCallState::CALL_STATUS_DIALING,
        TelCallState::CALL_STATUS_ALERTING,
        TelCallState::CALL_STATUS_INCOMING,
        TelCallState::CALL_STATUS_WAITING,
    };
    for (auto state : transientStates) {
        CallObjectManager::callObjectPtrList_.clear();
        ClearPending();
        CallDetailInfo pendingInfo;
        FillCsInfo(pendingInfo, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
        PushPending(pendingInfo, NowMs());
        AddCSCall(state, TEST_TRANSIENT_INDEX);

        callStatusManagerPtr_->ReplayTransientPendingIncomingCalls();
        EXPECT_EQ(PendingSize(), 1U);
    }
}

/**
 * @tc.number   Telephony_TransientReplay_002_NoPending
 * @tc.name     无缓存来电时不重放
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientReplay_002_NoPending, Function | MediumTest | Level1)
{
    callStatusManagerPtr_->ReplayTransientPendingIncomingCalls();
    EXPECT_EQ(PendingSize(), 0U);
}

/**
 * @tc.number   Telephony_TransientReplay_003_ExpiredPending
 * @tc.name     重放时丢弃过期缓存
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientReplay_003_ExpiredPending, Function | MediumTest | Level1)
{
    CallDetailInfo expiredInfo;
    FillCsInfo(expiredInfo, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    PushPending(expiredInfo, NowMs() - TRANSIENT_PENDING_INCOMING_CALL_EXPIRE_MS - 1000);

    callStatusManagerPtr_->ReplayTransientPendingIncomingCalls();
    EXPECT_EQ(PendingSize(), 0U);
}

/**
 * @tc.number   Telephony_TransientReplay_004_ValidPending
 * @tc.name     无瞬态通话时重放有效缓存
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientReplay_004_ValidPending, Function | MediumTest | Level1)
{
    CallDetailInfo pendingInfo;
    FillCsInfo(pendingInfo, TelCallState::CALL_STATUS_DISCONNECTED, TEST_OTHER_INDEX);
    PushPending(pendingInfo, NowMs());
    ASSERT_EQ(PendingSize(), 1U);

    callStatusManagerPtr_->ReplayTransientPendingIncomingCalls();
    EXPECT_EQ(PendingSize(), 0U);
}

/**
 * @tc.number   Telephony_TransientSchedule_001_FirstAndDuplicate
 * @tc.name     首次调度置位，重复调度被忽略
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientSchedule_001_FirstAndDuplicate, Function | MediumTest | Level1)
{
    EXPECT_FALSE(callStatusManagerPtr_->transientReplayScheduled_);
    callStatusManagerPtr_->ScheduleTransientPendingIncomingReplay();
    EXPECT_TRUE(callStatusManagerPtr_->transientReplayScheduled_);
    callStatusManagerPtr_->ScheduleTransientPendingIncomingReplay();
    EXPECT_TRUE(callStatusManagerPtr_->transientReplayScheduled_);
}

/**
 * @tc.number   Telephony_TransientTryReplay_001_Active
 * @tc.name     ACTIVE上报触发立即重放
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientTryReplay_001_Active, Function | MediumTest | Level1)
{
    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_ACTIVE, TEST_OTHER_INDEX);
    callStatusManagerPtr_->TryReplayTransientPendingIncomingCalls(info);
    EXPECT_FALSE(callStatusManagerPtr_->transientReplayScheduled_);
}

/**
 * @tc.number   Telephony_TransientTryReplay_002_Disconnected
 * @tc.name     DISCONNECTED上报触发延迟重放调度
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientTryReplay_002_Disconnected, Function | MediumTest | Level1)
{
    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_DISCONNECTED, TEST_OTHER_INDEX);
    callStatusManagerPtr_->TryReplayTransientPendingIncomingCalls(info);
    EXPECT_TRUE(callStatusManagerPtr_->transientReplayScheduled_);
}

/**
 * @tc.number   Telephony_TransientTryReplay_003_OtherState
 * @tc.name     其他状态不触发重放
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientTryReplay_003_OtherState, Function | MediumTest | Level1)
{
    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    callStatusManagerPtr_->TryReplayTransientPendingIncomingCalls(info);
    EXPECT_FALSE(callStatusManagerPtr_->transientReplayScheduled_);
}

/**
 * @tc.number   Telephony_TransientIsSame_001_AllCases
 * @tc.name     同一待处理来电判定覆盖类型/voipCallId/index分支
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientIsSame_001_AllCases, Function | MediumTest | Level1)
{
    CallDetailInfo lhs;
    CallDetailInfo rhs;

    FillCsInfo(lhs, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    FillVoipInfo(rhs, TelCallState::CALL_STATUS_INCOMING, TEST_VOIP_CALL_ID);
    EXPECT_FALSE(callStatusManagerPtr_->IsSamePendingIncomingCall(lhs, rhs));

    FillVoipInfo(lhs, TelCallState::CALL_STATUS_INCOMING, TEST_VOIP_CALL_ID);
    FillVoipInfo(rhs, TelCallState::CALL_STATUS_INCOMING, TEST_VOIP_CALL_ID);
    EXPECT_TRUE(callStatusManagerPtr_->IsSamePendingIncomingCall(lhs, rhs));
    FillVoipInfo(rhs, TelCallState::CALL_STATUS_INCOMING, "transient-voip-2");
    EXPECT_FALSE(callStatusManagerPtr_->IsSamePendingIncomingCall(lhs, rhs));

    FillCsInfo(lhs, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    FillCsInfo(rhs, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    EXPECT_TRUE(callStatusManagerPtr_->IsSamePendingIncomingCall(lhs, rhs));
    FillCsInfo(rhs, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX + 1);
    EXPECT_FALSE(callStatusManagerPtr_->IsSamePendingIncomingCall(lhs, rhs));
}

/**
 * @tc.number   Telephony_TransientHandle_001_E2eIntercept
 * @tc.name     瞬态通话在场时HandleCallReportInfo缓存来电且不建对象
 * @tc.desc     Function test
 */
HWTEST_F(TransientCallTest, Telephony_TransientHandle_001_E2eIntercept, Function | MediumTest | Level1)
{
    AddCSCall(TelCallState::CALL_STATUS_DIALING, TEST_TRANSIENT_INDEX);
    CallDetailInfo info;
    FillCsInfo(info, TelCallState::CALL_STATUS_INCOMING, TEST_OTHER_INDEX);
    EXPECT_EQ(callStatusManagerPtr_->HandleCallReportInfo(info), TELEPHONY_SUCCESS);
    EXPECT_EQ(PendingSize(), 1U);
    EXPECT_EQ(CallObjectManager::GetAllCallList().size(), 1U);
}
} // namespace Telephony
} // namespace OHOS
