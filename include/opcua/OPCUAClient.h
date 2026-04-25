#pragma once

#include <string>
#include <vector>
#include <atomic>
#include <mutex>
#include <functional>
#include <chrono>
#include <type_traits>

#include <open62541/client.h>
#include <open62541/client_config_default.h>
#include <open62541/client_highlevel.h>

#include "config/Configuration.h"
#include "core/ReadResult.h"

namespace opcua2http {

class OPCUAClient {
public:
    enum class ConnectionState {
        DISCONNECTED,
        CONNECTING,
        CONNECTED,
        RECONNECTING,
        CONNECTION_ERROR
    };

    using StateChangeCallback = std::function<void(ConnectionState state, UA_StatusCode statusCode)>;

    OPCUAClient();
    ~OPCUAClient();

    OPCUAClient(const OPCUAClient&) = delete;
    OPCUAClient& operator=(const OPCUAClient&) = delete;

    bool initialize(const Configuration& config);
    bool connect();
    void disconnect();
    bool isConnected() const;
    ConnectionState getConnectionState() const;
    UA_Client* getClient() const;
    ReadResult readNode(const std::string& nodeId);
    std::vector<ReadResult> readNodes(const std::vector<std::string>& nodeIds);

    // NEW: Batch reading capabilities for efficient multi-node reads
    std::vector<ReadResult> readNodesBatch(const std::vector<std::string>& nodeIds);

    // NEW: Enhanced connection state management for cache fallback
    std::string getLastError() const;

    // NEW: Connection timeout and retry configuration
    void setReadTimeout(std::chrono::milliseconds timeout);
    void setRetryCount(int retries);
    void setConnectionTimeout(std::chrono::milliseconds timeout);

    // NEW: Enhanced connection management
    bool isConnectionHealthy() const;
    bool performHealthCheck() const;  // Lightweight health check without state changes
    std::chrono::steady_clock::time_point getLastConnectionAttempt() const;
    std::chrono::milliseconds getTimeSinceLastAttempt() const;

    void setStateChangeCallback(StateChangeCallback callback);
    UA_StatusCode runIterate(uint16_t timeoutMs = 0);
    const std::string& getEndpoint() const;
    std::string getConnectionInfo() const;

    // Serialize all open62541 client API access through this helper.
    // open62541's UA_Client is not thread-safe: every call site that uses
    // the raw UA_Client* must hold clientMutex_. The action receives a
    // valid UA_Client* (non-null) and must not retain it past the call.
    // Returns the action's return value, or a default-constructed value if
    // the client is gone (no-op for void-returning actions).
    template <typename F>
    auto withClient(F&& action) -> decltype(action(static_cast<UA_Client*>(nullptr))) {
        using R = decltype(action(static_cast<UA_Client*>(nullptr)));
        std::lock_guard<std::mutex> lock(clientMutex_);
        if constexpr (std::is_void_v<R>) {
            if (client_) {
                action(client_);
            }
            return;
        } else {
            if (!client_) {
                return R{};
            }
            return action(client_);
        }
    }

    // Try-lock variant: returns false immediately if another thread holds
    // the client lock. Useful for opportunistic background work that must
    // not block real requests. On success, runs `action(UA_Client*)`.
    template <typename F>
    bool tryWithClient(F&& action) {
        std::unique_lock<std::mutex> lock(clientMutex_, std::try_to_lock);
        if (!lock.owns_lock() || !client_) {
            return false;
        }
        action(client_);
        return true;
    }

    // Force the connection state to DISCONNECTED (used by the reconnection
    // manager when runIterate reports a fatal status code, so we don't
    // depend solely on open62541 firing the state callback).
    void markDisconnected(UA_StatusCode statusCode = UA_STATUSCODE_BADCONNECTIONCLOSED);

private:
    UA_Client* client_;
    UA_ClientConfig* config_;
    Configuration appConfig_;
    std::string endpoint_;
    std::atomic<ConnectionState> connectionState_;
    std::atomic<bool> initialized_;
    mutable std::mutex clientMutex_;
    StateChangeCallback stateChangeCallback_;
    std::chrono::steady_clock::time_point lastConnectionAttempt_;

    // NEW: Enhanced connection and error management
    std::string lastError_;
    std::chrono::milliseconds readTimeout_;
    std::chrono::milliseconds connectionTimeout_;
    int retryCount_;
    size_t batchSize_;
    std::atomic<bool> connectionHealthy_;
    mutable std::mutex errorMutex_;

    static void stateCallback(UA_Client *client,
                            UA_SecureChannelState channelState,
                            UA_SessionState sessionState,
                            UA_StatusCode recoveryStatus);
    UA_NodeId parseNodeId(const std::string& nodeIdStr);
    ReadResult convertDataValue(const std::string& nodeId, const UA_DataValue& dataValue);
    std::string statusCodeToString(UA_StatusCode statusCode) const;
    std::string variantToString(const UA_Variant& variant);
    uint64_t getCurrentTimestamp();
    uint64_t dateTimeToTimestamp(UA_DateTime dateTime);
    bool configureClientSecurity();
    void updateConnectionState(ConnectionState newState, UA_StatusCode statusCode = UA_STATUSCODE_GOOD);
    bool validateNodeIdFormat(const std::string& nodeIdStr);

    // NEW: Batch reading helper methods
    std::vector<ReadResult> performBatchRead(const std::vector<std::string>& nodeIds);
    UA_ReadRequest createReadRequest(const std::vector<std::string>& nodeIds);
    std::vector<ReadResult> processReadResponse(const std::vector<std::string>& nodeIds,
                                               const UA_ReadResponse& response);
    void setLastError(const std::string& error);
};

} // namespace opcua2http
