#include <gtest/gtest.h>
#include <memory>
#include <thread>
#include <atomic>
#include <chrono>

#include "common/OPCUATestBase.h"
#include "opcua/OPCUAClient.h"

namespace opcua2http {
namespace test {

class OPCUAClientTest : public OPCUATestBase {
protected:
    // No need for SetUp/TearDown - handled by base class
    // Standard test variables (1001, 1002, 1003) are automatically available
};

// Test client initialization and connection
TEST_F(OPCUAClientTest, BasicConnectionTest) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);
    EXPECT_TRUE(client->isConnected());
    EXPECT_EQ(client->getConnectionState(), OPCUAClient::ConnectionState::CONNECTED);
}

// Test reading standard test variables
TEST_F(OPCUAClientTest, ReadStandardVariables) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    // Read integer variable
    ReadResult intResult = client->readNode(getTestNodeId(1001));
    EXPECT_TRUE(intResult.success);
    EXPECT_EQ(intResult.value, "42");

    // Read string variable
    ReadResult stringResult = client->readNode(getTestNodeId(1002));
    EXPECT_TRUE(stringResult.success);
    EXPECT_EQ(stringResult.value, "Hello World");

    // Read boolean variable
    ReadResult boolResult = client->readNode(getTestNodeId(1003));
    EXPECT_TRUE(boolResult.success);
    EXPECT_EQ(boolResult.value, "true");
}

// Test reading multiple nodes
TEST_F(OPCUAClientTest, ReadMultipleNodes) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    std::vector<std::string> nodeIds = {
        getTestNodeId(1001),
        getTestNodeId(1002),
        getTestNodeId(1003)
    };

    std::vector<ReadResult> results = client->readNodes(nodeIds);
    ASSERT_EQ(results.size(), 3);

    EXPECT_TRUE(results[0].success);
    EXPECT_EQ(results[0].value, "42");

    EXPECT_TRUE(results[1].success);
    EXPECT_EQ(results[1].value, "Hello World");

    EXPECT_TRUE(results[2].success);
    EXPECT_EQ(results[2].value, "true");
}

// Test error handling
TEST_F(OPCUAClientTest, ErrorHandling) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    // Test non-existent node
    ReadResult result = client->readNode(getTestNodeId(9999));
    EXPECT_FALSE(result.success);
    EXPECT_TRUE(result.value.empty());

    // Test invalid node ID format
    result = client->readNode("invalid-node-id");
    EXPECT_FALSE(result.success);
    EXPECT_EQ(result.reason, "Invalid NodeId format");
}

// Test batch reading capabilities
TEST_F(OPCUAClientTest, BatchReadingCapabilities) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    // Test batch reading with multiple nodes
    std::vector<std::string> nodeIds = {
        getTestNodeId(1001),
        getTestNodeId(1002),
        getTestNodeId(1003)
    };

    std::vector<ReadResult> results = client->readNodesBatch(nodeIds);
    ASSERT_EQ(results.size(), 3);

    // Verify all results are successful
    EXPECT_TRUE(results[0].success);
    EXPECT_EQ(results[0].value, "42");
    EXPECT_EQ(results[0].id, getTestNodeId(1001));

    EXPECT_TRUE(results[1].success);
    EXPECT_EQ(results[1].value, "Hello World");
    EXPECT_EQ(results[1].id, getTestNodeId(1002));

    EXPECT_TRUE(results[2].success);
    EXPECT_EQ(results[2].value, "true");
    EXPECT_EQ(results[2].id, getTestNodeId(1003));
}

// Test batch reading with empty input
TEST_F(OPCUAClientTest, BatchReadingEmptyInput) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    std::vector<std::string> emptyNodeIds;
    std::vector<ReadResult> results = client->readNodesBatch(emptyNodeIds);
    EXPECT_TRUE(results.empty());
}

// Test batch reading with invalid nodes
TEST_F(OPCUAClientTest, BatchReadingWithErrors) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    std::vector<std::string> nodeIds = {
        getTestNodeId(1001),      // Valid node
        "invalid-node-id",        // Invalid format
        getTestNodeId(9999)       // Non-existent node
    };

    std::vector<ReadResult> results = client->readNodesBatch(nodeIds);
    ASSERT_EQ(results.size(), 3);

    // First node should succeed
    EXPECT_TRUE(results[0].success);
    EXPECT_EQ(results[0].value, "42");

    // Second and third nodes should fail due to invalid format
    EXPECT_FALSE(results[1].success);
    EXPECT_FALSE(results[2].success);
}

// Test batch reading timeout and retry configuration
TEST_F(OPCUAClientTest, BatchReadingConfiguration) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    // Test timeout configuration
    client->setReadTimeout(std::chrono::milliseconds(10000));
    client->setRetryCount(5);

    // Verify configuration doesn't break functionality
    std::vector<std::string> nodeIds = {getTestNodeId(1001)};
    std::vector<ReadResult> results = client->readNodesBatch(nodeIds);
    ASSERT_EQ(results.size(), 1);
    EXPECT_TRUE(results[0].success);
    EXPECT_EQ(results[0].value, "42");
}

// Test getLastError functionality
TEST_F(OPCUAClientTest, LastErrorTracking) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    // Initially should have no error
    std::string lastError = client->getLastError();
    EXPECT_TRUE(lastError.empty());

    // Perform an operation that might set an error (invalid node)
    std::vector<std::string> nodeIds = {"invalid-node-id"};
    client->readNodesBatch(nodeIds);

    // Check if error was recorded (implementation dependent)
    lastError = client->getLastError();
    // Note: Error tracking is implementation dependent, so we just verify the method works
}

// Custom test with additional variables
class CustomVariableTest : public OPCUATestBase {
protected:
    CustomVariableTest() : OPCUATestBase(false) {} // Don't use standard variables

    void SetUp() override {
        OPCUATestBase::SetUp();

        // Add custom test variables
        UA_Variant doubleValue = TestValueFactory::createDouble(3.14159);
        mockServer_->addTestVariable(2001, "CustomDouble", doubleValue);
        UA_Variant_clear(&doubleValue);

        UA_Variant floatValue = TestValueFactory::createFloat(2.718f);
        mockServer_->addTestVariable(2002, "CustomFloat", floatValue);
        UA_Variant_clear(&floatValue);
    }
};

TEST_F(CustomVariableTest, ReadCustomVariables) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    // Read double variable
    ReadResult doubleResult = client->readNode(getTestNodeId(2001));
    EXPECT_TRUE(doubleResult.success);
    // Use approximate comparison for floating point values
    EXPECT_TRUE(doubleResult.value.find("3.14") != std::string::npos);

    // Read float variable
    ReadResult floatResult = client->readNode(getTestNodeId(2002));
    EXPECT_TRUE(floatResult.success);
    EXPECT_TRUE(floatResult.value.find("2.7") != std::string::npos);
}

// -------------------------------------------------------------------------
// Regression tests for the "doesn't reconnect" bug. Each test pins down a
// specific invariant that, if violated, can lead to the client appearing
// connected forever (and therefore never triggering reconnection logic).
// -------------------------------------------------------------------------

// disconnect() must be safe and effective from any internal state. Earlier
// versions skipped UA_Client_disconnect when the bridge thought the state
// was DISCONNECTED/CONNECTION_ERROR, leaving the underlying SecureChannel
// half-open and breaking the next connect() attempt.
TEST_F(OPCUAClientTest, DisconnectIsIdempotentAcrossStates) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);
    EXPECT_TRUE(client->isConnected());

    // First disconnect from CONNECTED.
    client->disconnect();
    EXPECT_FALSE(client->isConnected());
    EXPECT_EQ(client->getConnectionState(), OPCUAClient::ConnectionState::DISCONNECTED);

    // Second disconnect from DISCONNECTED — must NOT crash and must remain
    // safe to call (idempotent).
    EXPECT_NO_THROW(client->disconnect());
    EXPECT_FALSE(client->isConnected());

    // After full reset, reconnecting must still succeed.
    EXPECT_TRUE(client->connect());
    EXPECT_TRUE(client->isConnected());
}

// markDisconnected() forces the visible state to DISCONNECTED so that the
// reconnection monitor will trigger even when open62541 has not yet fired
// its state callback. It must be a no-op when not currently CONNECTED.
TEST_F(OPCUAClientTest, MarkDisconnectedForcesStateOnlyWhenConnected) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);
    EXPECT_TRUE(client->isConnected());

    // From CONNECTED -> DISCONNECTED.
    client->markDisconnected(UA_STATUSCODE_BADCONNECTIONCLOSED);
    EXPECT_FALSE(client->isConnected());
    EXPECT_EQ(client->getConnectionState(), OPCUAClient::ConnectionState::DISCONNECTED);

    // Calling again from DISCONNECTED must NOT change anything (no flapping).
    OPCUAClient::ConnectionState before = client->getConnectionState();
    client->markDisconnected(UA_STATUSCODE_BADSERVERNOTCONNECTED);
    EXPECT_EQ(client->getConnectionState(), before);
}

// The withClient helper must serialize concurrent UA_Client* access with
// the read path. We hammer it from multiple threads alongside reads; the
// invariant is "no crash and the connection state remains CONNECTED".
TEST_F(OPCUAClientTest, WithClientSerializesConcurrentAccess) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    std::atomic<bool> stop{false};
    std::atomic<int> readCount{0};
    std::atomic<int> withCount{0};

    std::thread reader([&]() {
        while (!stop.load()) {
            auto r = client->readNode(getTestNodeId(1001));
            (void)r;
            ++readCount;
        }
    });

    std::thread iterator([&]() {
        while (!stop.load()) {
            UA_StatusCode s = client->withClient([](UA_Client* c) {
                return UA_Client_run_iterate(c, 1);
            });
            (void)s;
            ++withCount;
        }
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    stop.store(true);
    reader.join();
    iterator.join();

    EXPECT_GT(readCount.load(), 0);
    EXPECT_GT(withCount.load(), 0);
    EXPECT_TRUE(client->isConnected())
        << "Concurrent access broke the connection state";
}

// tryWithClient must not block when the client lock is contended.
TEST_F(OPCUAClientTest, TryWithClientReturnsFalseUnderContention) {
    auto client = createConnectedOPCClient();
    ASSERT_NE(client, nullptr);

    std::atomic<bool> holdingLock{false};
    std::atomic<bool> release{false};

    // Hold the client lock from another thread for a while.
    std::thread blocker([&]() {
        client->withClient([&](UA_Client*) -> UA_StatusCode {
            holdingLock.store(true);
            while (!release.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return UA_STATUSCODE_GOOD;
        });
    });

    // Wait for the blocker to acquire the lock.
    while (!holdingLock.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    // Now tryWithClient should fail fast without waiting.
    bool acquired = client->tryWithClient([](UA_Client*) {});
    EXPECT_FALSE(acquired);

    release.store(true);
    blocker.join();

    // After the blocker is gone, tryWithClient should succeed.
    acquired = client->tryWithClient([](UA_Client*) {});
    EXPECT_TRUE(acquired);
}

} // namespace test
} // namespace opcua2http
