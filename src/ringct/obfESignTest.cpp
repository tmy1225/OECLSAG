#include <iostream>
#include <vector>
#include <string>
#include <chrono>
#include <random>
#include <zmq.hpp>
#include "obfESignSrv.h"
#include "crypto/crypto.h"
#include "ringct/rctOps.h"
#include "common/util.h"

using namespace std;
using namespace rct;
using namespace crypto;

// Test data generator class using proper Monero crypto
class CLSAGTestData
{
private:
    std::mt19937 rng;

public:
    CLSAGTestData() : rng(std::chrono::steady_clock::now().time_since_epoch().count()) {}

    clsag_sign_req generateTestRequest(size_t ring_size = 3, unsigned int signing_index = 1)
    {
        clsag_sign_req req;

        // Generate test message using proper hash
        req.message = rct::hash_to_scalar(rct::identity());

        // Generate ring of valid public keys
        req.P.resize(ring_size);
        req.C.resize(ring_size);
        req.C_nonzero.resize(ring_size);

        // Generate valid key pairs for the ring
        std::vector<crypto::secret_key> secret_keys(ring_size);
        std::vector<crypto::public_key> public_keys(ring_size);

        for (size_t i = 0; i < ring_size; ++i)
        {
            // Generate valid keypair
            crypto::generate_keys(public_keys[i], secret_keys[i]);

            // Convert to rct format
            req.P[i] = rct::pk2rct(public_keys[i]);

            // Generate valid commitment keys
            rct::skpkGen(req.C_nonzero[i], req.C[i]);
        }

        // Set the actual signing key (convert from crypto format to rct format)
        req.p = rct::sk2rct(secret_keys[signing_index]);

        // Generate valid commitment private key
        req.z = rct::skGen();

        // Generate valid commitment offset
        req.C_offset = rct::identity(); // Use identity for simplicity

        // Set signing index
        req.l = signing_index;

        return req;
    }

    // Generate a simple test request with known good values
    clsag_sign_req generateSimpleTestRequest()
    {
        clsag_sign_req req;

        // Use simple, known-good values
        req.message = rct::zero();

        // Generate 3-member ring
        size_t ring_size = 3;
        req.P.resize(ring_size);
        req.C.resize(ring_size);
        req.C_nonzero.resize(ring_size);

        // Generate the signing key first
        crypto::public_key pub;
        crypto::secret_key sec;
        crypto::generate_keys(pub, sec);

        req.p = rct::sk2rct(sec);
        req.P[0] = rct::pk2rct(pub); // Signer is at index 0

        // Generate decoy keys
        for (size_t i = 1; i < ring_size; ++i)
        {
            crypto::public_key decoy_pub;
            crypto::secret_key decoy_sec;
            crypto::generate_keys(decoy_pub, decoy_sec);
            req.P[i] = rct::pk2rct(decoy_pub);
        }

        // Generate commitment keys properly
        for (size_t i = 0; i < ring_size; ++i)
        {
            // Generate commitment key pair
            rct::key commit_sec, commit_pub;
            rct::skpkGen(commit_sec, commit_pub);
            req.C[i] = commit_pub;
            req.C_nonzero[i] = commit_pub; // For simplicity, use same value
        }

        // Generate commitment private key
        req.z = rct::skGen();

        // Use identity for offset
        req.C_offset = rct::identity();

        // Sign at index 0
        req.l = 0;

        return req;
    }
};

class CLSAGTestClient
{
private:
    zmq::context_t ctx;
    zmq::socket_t sock;

public:
    CLSAGTestClient() : ctx(1), sock(ctx, zmq::socket_type::req)
    {
        sock.connect("tcp://localhost:5555");
        // Give socket time to connect
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    ~CLSAGTestClient()
    {
        sock.close();
    }

    bool testSignature(clsag_sign_req &req)
    { // Remove const
        try
        {
            // Validate request before sending
            if (!validateRequest(req))
            {
                cerr << "Invalid test request generated!" << endl;
                return false;
            }

            // Serialize request
            string req_buf;
            serialization::dump_binary(req, req_buf);

            cout << "Sending request of size: " << req_buf.size() << " bytes" << endl;
            cout << "Ring size: " << req.P.size() << ", Signing index: " << req.l << endl;

            // Send request
            zmq::message_t request(req_buf.data(), req_buf.size());
            auto start_time = std::chrono::high_resolution_clock::now();
            sock.send(request, zmq::send_flags::none);

            // Receive response
            zmq::message_t reply;
            sock.recv(reply, zmq::recv_flags::none);
            auto end_time = std::chrono::high_resolution_clock::now();

            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
            cout << "Received response of size: " << reply.size() << " bytes" << endl;
            cout << "Round-trip time: " << duration.count() << " ms" << endl;

            // Deserialize response
            clsag signature;
            serialization::parse_binary(reply.to_string(), signature);

            cout << "Signature generated successfully!" << endl;
            cout << "Signature components:" << endl;
            cout << "  - s vector size: " << signature.s.size() << endl;
            cout << "  - c1 present: " << !rct::equalKeys(signature.c1, rct::zero()) << endl;
            cout << "  - I present: " << !rct::equalKeys(signature.I, rct::zero()) << endl;
            cout << "  - D present: " << !rct::equalKeys(signature.D, rct::zero()) << endl;

            return true;
        }
        catch (const exception &e)
        {
            cerr << "Test failed with error: " << e.what() << endl;
            return false;
        }
    }

private:
    bool validateRequest(const clsag_sign_req &req)
    {
        // Basic validation
        if (req.P.empty() || req.C.empty() || req.C_nonzero.empty())
        {
            cerr << "Empty key vectors" << endl;
            return false;
        }

        if (req.P.size() != req.C.size() || req.P.size() != req.C_nonzero.size())
        {
            cerr << "Key vector size mismatch" << endl;
            return false;
        }

        if (req.l >= req.P.size())
        {
            cerr << "Signing index out of range" << endl;
            return false;
        }

        // Validate that keys are not zero
        for (size_t i = 0; i < req.P.size(); ++i)
        {
            if (rct::equalKeys(req.P[i], rct::zero()))
            {
                cerr << "Zero public key at index " << i << endl;
                return false;
            }
        }

        if (rct::equalKeys(req.p, rct::zero()))
        {
            cerr << "Zero private key" << endl;
            return false;
        }

        return true;
    }
};

void runBasicTests()
{
    cout << "=== Running Basic CLSAG Tests ===" << endl;

    CLSAGTestClient client;
    CLSAGTestData testData;

    // Test 1: Simple test with known good values
    cout << "\nTest 1: Simple ring signature (3 members, basic)" << endl;
    auto req1 = testData.generateSimpleTestRequest();
    bool result1 = client.testSignature(req1);
    cout << "Result: " << (result1 ? "PASS" : "FAIL") << endl;

    // Test 2: Small ring (3 members)
    cout << "\nTest 2: Small ring signature (3 members)" << endl;
    auto req2 = testData.generateTestRequest(3, 1);
    bool result2 = client.testSignature(req2);
    cout << "Result: " << (result2 ? "PASS" : "FAIL") << endl;

    // Test 3: Medium ring (5 members)
    cout << "\nTest 3: Medium ring signature (5 members)" << endl;
    auto req3 = testData.generateTestRequest(5, 2);
    bool result3 = client.testSignature(req3);
    cout << "Result: " << (result3 ? "PASS" : "FAIL") << endl;

    // Test 4: Edge case - signing index 0
    cout << "\nTest 4: Edge case - signing at index 0" << endl;
    auto req4 = testData.generateTestRequest(4, 0);
    bool result4 = client.testSignature(req4);
    cout << "Result: " << (result4 ? "PASS" : "FAIL") << endl;
}

void runPerformanceTests()
{
    cout << "\n=== Running Performance Tests ===" << endl;

    CLSAGTestClient client;
    CLSAGTestData testData;

    vector<size_t> ring_sizes = {3, 5, 7, 11}; // Start with smaller sizes

    for (size_t ring_size : ring_sizes)
    {
        cout << "\nPerformance test - Ring size: " << ring_size << endl;

        auto req = testData.generateTestRequest(ring_size, ring_size / 2);

        auto start = std::chrono::high_resolution_clock::now();
        bool success = client.testSignature(req);
        auto end = std::chrono::high_resolution_clock::now();

        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

        cout << "Success: " << (success ? "YES" : "NO") << endl;
        cout << "Time: " << duration.count() << " μs" << endl;
        if (success)
        {
            cout << "Rate: " << (1000000.0 / duration.count()) << " signatures/sec" << endl;
        }
    }
}

void runStressTest()
{
    cout << "\n=== Running Stress Test ===" << endl;

    CLSAGTestClient client;
    CLSAGTestData testData;

    const int num_tests = 20; // Reduced for initial testing
    int successes = 0;

    auto start_time = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < num_tests; ++i)
    {
        // Use smaller ring sizes for stability
        size_t ring_size = 3 + (i % 5); // Ring sizes from 3 to 7
        unsigned int signing_index = i % ring_size;

        auto req = testData.generateTestRequest(ring_size, signing_index);

        if (client.testSignature(req))
        {
            successes++;
        }

        if ((i + 1) % 5 == 0)
        {
            cout << "Completed " << (i + 1) << "/" << num_tests << " tests..." << endl;
        }
    }

    auto end_time = std::chrono::high_resolution_clock::now();
    auto total_duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);

    cout << "\nStress Test Results:" << endl;
    cout << "Total tests: " << num_tests << endl;
    cout << "Successes: " << successes << endl;
    cout << "Failures: " << (num_tests - successes) << endl;
    cout << "Success rate: " << (100.0 * successes / num_tests) << "%" << endl;
    cout << "Total time: " << total_duration.count() << " ms" << endl;
    cout << "Average time per signature: " << (total_duration.count() / (double)num_tests) << " ms" << endl;
}

int main(int argc, char *argv[])
{
    cout << "CLSAG Signature Server Test Client" << endl;
    cout << "Using proper Monero cryptography for key generation" << endl;
    cout << "Connecting to server at tcp://localhost:5555" << endl;

    try
    {
        // Give user option to choose test type
        if (argc > 1)
        {
            string test_type = argv[1];
            if (test_type == "basic")
            {
                runBasicTests();
            }
            else if (test_type == "performance")
            {
                runPerformanceTests();
            }
            else if (test_type == "stress")
            {
                runStressTest();
            }
            else
            {
                cout << "Unknown test type. Available options: basic, performance, stress" << endl;
                return 1;
            }
        }
        else
        {
            // Run basic tests by default
            runBasicTests();
        }
    }
    catch (const exception &e)
    {
        cerr << "Fatal error: " << e.what() << endl;
        return 1;
    }

    cout << "\nTest client finished." << endl;
    return 0;
}

// Utility function to print key in hex (for debugging)
void printKey(const key &k, const string &name)
{
    cout << name << ": ";
    for (int i = 0; i < 32; ++i)
    {
        printf("%02x", k.bytes[i]);
    }
    cout << endl;
}