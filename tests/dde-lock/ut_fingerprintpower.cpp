// SPDX-License-Identifier: GPL-3.0-or-later

#include "lockworker.h"
#include "../authentication_test_service.h"

#include <QTest>
#include <gtest/gtest.h>

using namespace AuthCommon;

class UT_FingerprintPower : public testing::Test
{
protected:
    void SetUp() override
    {
        if (qEnvironmentVariableIsEmpty("DBUS_SYSTEM_BUS_ADDRESS")
            || qgetenv("DBUS_SYSTEM_BUS_ADDRESS") != qgetenv("DBUS_SESSION_BUS_ADDRESS")) {
            GTEST_SKIP() << "Requires an isolated bus";
        }
        ASSERT_TRUE(service.start());
        model = new SessionBaseModel;
        worker = new LockWorker(model);
        model->currentUser()->m_name = account;
        model->updateFrameworkState(Available);
        model->m_visible = true;
        model->m_enableShellBlackMode = true;
        worker->m_account = account;
        worker->m_authFramework->CreateAuthController(account, AT_Password | AT_Fingerprint, Lock);
        ASSERT_TRUE(worker->m_authFramework->authSessionExist(account));
    }

    void TearDown() override
    {
        delete worker;
        delete model;
    }

    const QString account = "test-user";
    AuthenticationTestService service;
    SessionBaseModel *model = nullptr;
    LockWorker *worker = nullptr;
};

TEST_F(UT_FingerprintPower, DisplayCycleOnlyPausesFingerprint)
{
    worker->startAuthentication(account, AT_Password);
    worker->startAuthentication(account, AT_Fingerprint);
    worker->setFingerprintScreenOn(false);
    worker->setFingerprintScreenOn(false);
    EXPECT_EQ(service.calls().count("End:2"), 1);
    model->updateMFAFlag(false);
    worker->onAuthStateChanged(AT_Fingerprint, AS_Cancel, {});
    worker->setFingerprintScreenOn(true);
    worker->setFingerprintScreenOn(true);
    EXPECT_EQ(service.calls().count("Start:2"), 2);
    EXPECT_EQ(service.calls().count("Start:1"), 1);
    EXPECT_FALSE(service.calls().contains("End:1"));
    EXPECT_TRUE(worker->m_authFramework->authSessionExist(account));
}

TEST_F(UT_FingerprintPower, LockWhileBlackDefersOnlyFingerprint)
{
    model->setIsBlackMode(true);
    worker->startAuthentication(account, AT_Password | AT_Fingerprint);
    EXPECT_TRUE(service.calls().contains("Start:1"));
    EXPECT_FALSE(service.calls().contains("Start:2"));
    model->prepareForSleep(true);
    model->setIsBlackMode(false);
    EXPECT_FALSE(service.calls().contains("Start:2"));
    model->prepareForSleep(false);
    EXPECT_EQ(service.calls().count("Start:2"), 1);
}

TEST_F(UT_FingerprintPower, SuspendAndControllerDestructionForgetRequest)
{
    worker->startAuthentication(account, AT_Fingerprint);
    model->prepareForSleep(true);
    EXPECT_EQ(service.calls().count("End:2"), 1);
    worker->destroyAuthentication(account);
    model->prepareForSleep(false);
    EXPECT_EQ(service.calls().count("Start:2"), 1);
}

TEST_F(UT_FingerprintPower, EndCancelsRetryAndWake)
{
    worker->startAuthentication(account, AT_Fingerprint);
    worker->onAuthStateChanged(AT_Fingerprint, AS_Failure, {});
    model->setIsBlackMode(true);
    QTest::qWait(100);
    EXPECT_EQ(service.calls().count("Start:2"), 1);
    worker->endAuthentication(account, AT_Fingerprint);
    model->setIsBlackMode(false);
    EXPECT_EQ(service.calls().count("Start:2"), 1);
    worker->retryAuthentication(AT_Fingerprint);
    worker->endAuthentication(account, AT_All);
    QTest::qWait(100);
    EXPECT_EQ(service.calls().count("Start:2"), 1);
}

TEST_F(UT_FingerprintPower, MixedRequestPreservesMaskAndCompletedFactor)
{
    worker->startAuthentication(account, AT_Password | AT_Fingerprint);
    EXPECT_EQ(service.calls().count("Start:3"), 1);
    worker->onAuthStateChanged(AT_Fingerprint, AS_Success, {});
    model->setIsBlackMode(true);
    model->setIsBlackMode(false);
    EXPECT_FALSE(service.calls().contains("Start:2"));
    EXPECT_FALSE(service.calls().contains("End:2"));
}

TEST_F(UT_FingerprintPower, HiddenOrInactiveSessionCannotResume)
{
    worker->startAuthentication(account, AT_Fingerprint);
    model->setIsBlackMode(true);
    worker->m_sessionActive = false;
    model->setIsBlackMode(false);
    EXPECT_EQ(service.calls().count("Start:2"), 1);
    worker->m_sessionActive = true;
    model->m_visible = false;
    worker->refreshFingerprint();
    EXPECT_EQ(service.calls().count("Start:2"), 1);
}
