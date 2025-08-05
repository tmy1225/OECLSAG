#include <iostream>
#include <vector>
#include <string>
#include <cstring>
#include <cassert>
#include <stdio.h>
#include "obfSignSrv.h"

int main()
{
    zmq::context_t ctx;
    zmq::socket_t sock(ctx, zmq::socket_type::rep);
    sock.bind("tcp://*:5555");

    std::cout << "Plain CLSAG Server listening on tcp://*:5555" << std::endl;

    while (1)
    {
        zmq::message_t req_msg;
        clsag_sign_req sign_req;

        sock.recv(req_msg, zmq::recv_flags::none);
        std::cout << "Received message of size: " << req_msg.size() << " bytes" << std::endl;
        print_hex_dump(req_msg.to_string(), "[IN]");

        serialization::parse_binary(req_msg.to_string(), sign_req);
        clsag sig = original_CLSAG_Gen(sign_req);

        string blob;
        serialization::dump_binary(sig, blob);
        std::cout << "Sending response of size: " << blob.size() << " bytes" << std::endl;
        print_hex_dump(blob, "[OUT]");
        zmq::message_t res_msg(blob.data(), blob.size());
        sock.send(res_msg, zmq::send_flags::none);
    }
    sock.close();
    return 0;
}

clsag local_CLSAG_Gen(const key &message,
                      const keyV &P,
                      const key &p,
                      const keyV &C,
                      const key &z,
                      const keyV &C_nonzero,
                      const key &C_offset,
                      const unsigned int l)
{
    try
    {
        // Initialize ZMQ context and socket using zmq.hpp
        zmq::context_t ctx;
        zmq::socket_t sock(ctx, zmq::socket_type::rep);

        // Connect to server
        sock.connect("tcp://localhost:5555");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        // Create and populate request structure
        clsag_sign_req req;
        req.message = message;
        req.P = P;
        req.p = p;
        req.C = C;
        req.z = z;
        req.C_nonzero = C_nonzero;
        req.C_offset = C_offset;
        req.l = l;

        // Serialize request
        string req_buf;
        serialization::dump_binary(req, req_buf);

        // Send request
        zmq::message_t request(req_buf);
        sock.send(request, zmq::send_flags::none);

        // Receive response
        zmq::message_t reply;
        sock.recv(reply, zmq::recv_flags::none);

        // Deserialize response
        clsag signature;
        serialization::parse_binary(reply.to_string(), signature);

        return signature;
    }
    catch (const exception &e)
    {
        throw runtime_error("ZMQ communication failed: " + string(e.what()));
    }
}

clsag original_CLSAG_Gen(const clsag_sign_req &req)
{
    return mCLSAG_Gen(req.message,
                      req.P,
                      req.p,
                      req.C,
                      req.z,
                      req.C_nonzero,
                      req.C_offset,
                      req.l,
                      hw::get_device("default"));
}

clsag mCLSAG_Gen(const key &message,
                 const keyV &P,
                 const key &p,
                 const keyV &C,
                 const key &z,
                 const keyV &C_nonzero,
                 const key &C_offset,
                 const unsigned int l,
                 hw::device &hwdev)
{
    clsag sig;
    size_t n = P.size(); // ring size
    CHECK_AND_ASSERT_THROW_MES(n == C.size(), "Signing and commitment key vector sizes must match!");
    CHECK_AND_ASSERT_THROW_MES(n == C_nonzero.size(), "Signing and commitment key vector sizes must match!");
    CHECK_AND_ASSERT_THROW_MES(l < n, "Signing index out of range!");

    // Key images
    ge_p3 H_p3;
    hash_to_p3(H_p3, P[l]);
    key H;
    ge_p3_tobytes(H.bytes, &H_p3);

    key D;

    // Initial values
    key a;
    key aG;
    key aH;

    hwdev.clsag_prepare(p, z, sig.I, D, H, a, aG, aH);

    geDsmp I_precomp;
    geDsmp D_precomp;
    precomp(I_precomp.k, sig.I);
    precomp(D_precomp.k, D);

    // Offset key image
    scalarmultKey(sig.D, D, INV_EIGHT);

    // Aggregation hashes
    keyV mu_P_to_hash(2 * n + 4); // domain, I, D, P, C, C_offset
    keyV mu_C_to_hash(2 * n + 4); // domain, I, D, P, C, C_offset
    sc_0(mu_P_to_hash[0].bytes);
    memcpy(mu_P_to_hash[0].bytes, config::HASH_KEY_CLSAG_AGG_0, sizeof(config::HASH_KEY_CLSAG_AGG_0) - 1);
    sc_0(mu_C_to_hash[0].bytes);
    memcpy(mu_C_to_hash[0].bytes, config::HASH_KEY_CLSAG_AGG_1, sizeof(config::HASH_KEY_CLSAG_AGG_1) - 1);
    for (size_t i = 1; i < n + 1; ++i)
    {
        mu_P_to_hash[i] = P[i - 1];
        mu_C_to_hash[i] = P[i - 1];
    }
    for (size_t i = n + 1; i < 2 * n + 1; ++i)
    {
        mu_P_to_hash[i] = C_nonzero[i - n - 1];
        mu_C_to_hash[i] = C_nonzero[i - n - 1];
    }
    mu_P_to_hash[2 * n + 1] = sig.I;
    mu_P_to_hash[2 * n + 2] = sig.D;
    mu_P_to_hash[2 * n + 3] = C_offset;
    mu_C_to_hash[2 * n + 1] = sig.I;
    mu_C_to_hash[2 * n + 2] = sig.D;
    mu_C_to_hash[2 * n + 3] = C_offset;
    key mu_P, mu_C;
    mu_P = hash_to_scalar(mu_P_to_hash);
    mu_C = hash_to_scalar(mu_C_to_hash);

    // Initial commitment
    keyV c_to_hash(2 * n + 5); // domain, P, C, C_offset, message, aG, aH
    key c;
    sc_0(c_to_hash[0].bytes);
    memcpy(c_to_hash[0].bytes, config::HASH_KEY_CLSAG_ROUND, sizeof(config::HASH_KEY_CLSAG_ROUND) - 1);
    for (size_t i = 1; i < n + 1; ++i)
    {
        c_to_hash[i] = P[i - 1];
        c_to_hash[i + n] = C_nonzero[i - 1];
    }
    c_to_hash[2 * n + 1] = C_offset;
    c_to_hash[2 * n + 2] = message;

    c_to_hash[2 * n + 3] = aG;
    c_to_hash[2 * n + 4] = aH;

    hwdev.clsag_hash(c_to_hash, c);

    size_t i;
    i = (l + 1) % n;
    if (i == 0)
        copy(sig.c1, c);

    // Decoy indices
    sig.s = keyV(n);
    key c_new;
    key L;
    key R;
    key c_p; // = c[i]*mu_P
    key c_c; // = c[i]*mu_C
    geDsmp P_precomp;
    geDsmp C_precomp;
    geDsmp H_precomp;
    ge_p3 Hi_p3;

    while (i != l)
    {
        sig.s[i] = skGen();
        sc_0(c_new.bytes);
        sc_mul(c_p.bytes, mu_P.bytes, c.bytes);
        sc_mul(c_c.bytes, mu_C.bytes, c.bytes);

        // Precompute points
        precomp(P_precomp.k, P[i]);
        precomp(C_precomp.k, C[i]);

        // Compute L
        addKeys_aGbBcC(L, sig.s[i], c_p, P_precomp.k, c_c, C_precomp.k);

        // Compute R
        hash_to_p3(Hi_p3, P[i]);
        ge_dsm_precomp(H_precomp.k, &Hi_p3);
        addKeys_aAbBcC(R, sig.s[i], H_precomp.k, c_p, I_precomp.k, c_c, D_precomp.k);

        c_to_hash[2 * n + 3] = L;
        c_to_hash[2 * n + 4] = R;
        hwdev.clsag_hash(c_to_hash, c_new);
        copy(c, c_new);

        i = (i + 1) % n;
        if (i == 0)
            copy(sig.c1, c);
    }

    // Compute final scalar
    hwdev.clsag_sign(c, a, p, z, mu_P, mu_C, sig.s[l]);
    memwipe(&a, sizeof(key));

    return sig;
}