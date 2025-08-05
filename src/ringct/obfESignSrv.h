#pragma once

#include <cstddef>
#include <vector>
#include <tuple>
#include <zmq.hpp>
#include <chrono>
#include <netinet/in.h>
#include "rctTypes.h"
#include "rctOps.h"
#include "cryptonote_basic/cryptonote_format_utils.h"
#include "cryptonote_config.h"
#include "serialization/serialization.h"
#include "serialization/binary_archive.h"
#include "serialization/binary_utils.h"

#include "crypto/paillier.h"

using namespace rct;
using namespace std;

// Hardcoded key
const auto mk_modulus = NTL::conv<NTL::ZZ>("2073122997697582089373627451482520637234563626177083945349991407812255368073321173201458636939747894642087414171455938371686727720778596222473282471106628001496731179229898005157441398598567476817283325966813393582761911305721521292322064644753567663537849720772565677546598589514335614874007012201235372290882377692509168700551025367600166641039631693007657996797197003534418554273729276829386268061447106394145592816717232926790042795002722206487951466445906091291913757900202695918797174627583148928385752896517510483107919677022944292701684764139750229496027223810874108315795048706723410130068860160438858635963111340754915695442897560132134159951084069520287064397693532959260352595115012598985894312946695376050576405348431365233219804893915212445666847453909181670091009199459704217096329902491176041687813014203943245306099974044435510737221306096615740098434196493444650871984201997446987849294511055818367181008399");
const auto mk_lambda = NTL::conv<NTL::ZZ>("345520499616263681562271241913753439539093937696180657558331901302042561345553528866909772823291315773681235695242656395281121286796432703745547078517771333582788529871649667526240233099761246136213887661135565597126985217620253548720344107458927943922974953462094279591099764919055935812334502033539228715147062948751528116758504227933361106839938615501276332799532833922403092378954879471564378010241184399024265469452872154465007132500453701081325244407651014734938307787328988929359446916897772516585503059021781264102351559167852786196440812504095990038126287875914165842679670224972843666431515177847770593794004194734141951287868363927902121631924831784520374284950912536243034051560025822539127342076065076075190394752795680305246135024490825958633439518921618393017066314639474911524521403335577061304152961168031674156415763949755179492962411185941633622309757257708287949483005961226800444972789868066494264929944");
const Paillier mkey(mk_modulus, mk_lambda);

// Debug function to print hex dump of message
void print_hex_dump(const std::string &data, const std::string &label)
{
    printf("%s (%zu bytes):\n", label.c_str(), data.size());
    const char *bytes = data.c_str();
    for (size_t i = 0; i < data.size(); ++i)
    {
        if (i % 16 == 0)
            printf("%04zx: ", i);
        printf("%02x ", (unsigned char)bytes[i]);
        if ((i + 1) % 16 == 0 || i == data.size() - 1)
            printf("\n");
    }
    printf("\n");
}

// Generate a CLSAG signature
// See paper by Goodell et al. (https://eprint.iacr.org/2019/654)
//
// The keys are set as follows:
//   P[l] == p*G
//   C[l] == z*G
//   C[i] == C_nonzero[i] - C_offset (for hashing purposes) for all i
clsag mCLSAG_Gen(const key &message,
                 const keyV &P,
                 const key &p,
                 const keyV &C,
                 const key &z,
                 const keyV &C_nonzero,
                 const key &C_offset,
                 const unsigned int l,
                 hw::device &hwdev);

clsag local_CLSAG_Gen(const key &message,
                      const keyV &P,
                      const key &p,
                      const keyV &C,
                      const key &z,
                      const keyV &C_nonzero,
                      const key &C_offset,
                      const unsigned int l);

clsag original_CLSAG_Gen(const clsag_sign_req &req);

clsag sign_then_enc_then_dec_CLSAG_Gen(const clsag_sign_req &req);
// clsag dec_eCLSAG();

bool encryptCLSAG(const clsag &sig, encd_clsag &target, const NTL::ZZ &modulus);

bool decryptCLSAG(const encd_clsag &sig, clsag &target, const NTL::ZZ &modulus, const NTL::ZZ &lambda);

bool decryptCLSAGViaServer(encd_clsag &esig, clsag &dsig,
                           const std::string &server_endpoint);

clsag _eCLSAG_Gen(const key &message,
                  const keyV &P,
                  const key &p,
                  const keyV &C,
                  const key &z,
                  const keyV &C_nonzero,
                  const key &C_offset,
                  const unsigned int l);

// =======================================================================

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

clsag _sign_then_enc_then_dec_CLSAG_Gen(const key &message,
                                        const keyV &P,
                                        const key &p,
                                        const keyV &C,
                                        const key &z,
                                        const keyV &C_nonzero,
                                        const key &C_offset,
                                        const unsigned int l)
{
    // clsag sig = mCLSAG_Gen(message,
    //                        P,
    //                        p,
    //                        C,
    //                        z,
    //                        C_nonzero,
    //                        C_offset,
    //                        l,
    //                        hw::get_device("default"));
    clsag sig = _eCLSAG_Gen(message,
                            P,
                            p,
                            C,
                            z,
                            C_nonzero,
                            C_offset,
                            l);
    encd_clsag esig;
    cout << "[P] modulus=" << mkey.modulus << endl;
    cout << "[P] lambda=" << mkey.lambda << endl;
    bool r;
    r = encryptCLSAG(sig, esig, mkey.modulus);
    assert(r);
    clsag dsig;
    // r = decryptCLSAG(esig, dsig, mkey.modulus, mkey.lambda);
    r = decryptCLSAGViaServer(esig, dsig, "tcp://localhost:5556");
    assert(r);
    return dsig;
}

bool encryptCLSAG(const clsag &sig, encd_clsag &target, const NTL::ZZ &modulus)
{
    // Convert clsag values to ZZ ints
    vector<NTL::ZZ> sn, esn;
    auto c1n = NTL::ZZFromBytes(sig.c1.bytes, 32);
    auto In = NTL::ZZFromBytes(sig.I.bytes, 32);
    auto Dn = NTL::ZZFromBytes(sig.D.bytes, 32);
    cout << "[E] c1n=" << c1n << endl;
    cout << "[E] In=" << In << endl;
    cout << "[E] Dn=" << Dn << endl;
    for (auto i : sig.s)
    {
        auto zz = NTL::ZZFromBytes(i.bytes, 32);
        cout << "[E] si=" << zz << endl;
        sn.push_back(zz);
    }

    // Encrypt ZZ ints
    auto c1 = paillier_encrypt(c1n, modulus);
    auto I = paillier_encrypt(In, modulus);
    auto D = paillier_encrypt(Dn, modulus);
    for (auto i : sn)
    {
        esn.push_back(paillier_encrypt(i, modulus));
    }

    // Store encrypted values (FIXED BUGS HERE)
    NTL::BytesFromZZ(target.c1.bytes, c1, PAILLIER_CT_BYTES);
    NTL::BytesFromZZ(target.I.bytes, I, PAILLIER_CT_BYTES);
    NTL::BytesFromZZ(target.D.bytes, D, PAILLIER_CT_BYTES);
    target.s.resize(esn.size());
    for (int i = 0; i < esn.size(); i++)
    {
        NTL::BytesFromZZ(target.s[i].bytes, esn[i], PAILLIER_CT_BYTES);
    }
    return true;
}

clsag sign_then_enc_then_dec_CLSAG_Gen(const clsag_sign_req &req)
{
    return _sign_then_enc_then_dec_CLSAG_Gen(req.message,
                                             req.P,
                                             req.p,
                                             req.C,
                                             req.z,
                                             req.C_nonzero,
                                             req.C_offset,
                                             req.l);
}

bool decryptCLSAG(const encd_clsag &sig, clsag &target, const NTL::ZZ &modulus, const NTL::ZZ &lambda)
{
    cout << "[P] modulus=" << mkey.modulus << endl;
    cout << "[P] lambda=" << mkey.lambda << endl;
    // Convert encrypted clsag values to ZZ ints
    auto c1_enc = NTL::ZZFromBytes(sig.c1.bytes, PAILLIER_CT_BYTES);
    auto I_enc = NTL::ZZFromBytes(sig.I.bytes, PAILLIER_CT_BYTES);
    auto D_enc = NTL::ZZFromBytes(sig.D.bytes, PAILLIER_CT_BYTES);
    cout << "[D] c1_enc=" << c1_enc << endl;
    cout << "[D] I_enc=" << I_enc << endl;
    cout << "[D] D_enc=" << D_enc << endl;
    // Decrypt ZZ ints
    auto c1n = paillier_decrypt(c1_enc, modulus, lambda);
    auto In = paillier_decrypt(I_enc, modulus, lambda);
    auto Dn = paillier_decrypt(D_enc, modulus, lambda);
    cout << "[D] c1n=" << c1n << endl;
    cout << "[D] In=" << In << endl;
    cout << "[D] Dn=" << Dn << endl;

    // Store decrypted values
    NTL::BytesFromZZ(target.c1.bytes, c1n, 32);
    NTL::BytesFromZZ(target.I.bytes, In, 32);
    NTL::BytesFromZZ(target.D.bytes, Dn, 32);

    // Decrypt s array
    target.s.resize(sig.s.size());
    for (int i = 0; i < sig.s.size(); i++)
    {
        auto s_enc = NTL::ZZFromBytes(sig.s[i].bytes, PAILLIER_CT_BYTES);
        auto sn = paillier_decrypt(s_enc, modulus, lambda);
        if (sn >= ed25519L)
        {
            sn = (sn - modulus) % ed25519L;
        }
        NTL::BytesFromZZ(target.s[i].bytes, sn, 32);
        cout << "[D] si=" << sn << endl;
    }

    return true;
}

clsag _eCLSAG_Gen(const key &message,
                  const keyV &P,
                  const key &p,
                  const keyV &C,
                  const key &z,
                  const keyV &C_nonzero,
                  const key &C_offset,
                  const unsigned int l)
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

    rct::skpkGen(a, aG);             // aG = a*G
    rct::scalarmultKey(aH, H, a);    // aH = a*H
    rct::scalarmultKey(sig.I, H, p); // I = p*H
    rct::scalarmultKey(D, H, z);     // D = z*H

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

    c = rct::hash_to_scalar(c_to_hash);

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
        c_new = rct::hash_to_scalar(c_to_hash);
        copy(c, c_new);

        i = (i + 1) % n;
        if (i == 0)
            copy(sig.c1, c);
    }

    // Compute final scalar
    rct::key s0_p_mu_P;
    sc_mul(s0_p_mu_P.bytes, mu_P.bytes, p.bytes);
    rct::key s0_add_z_mu_C;
    sc_muladd(s0_add_z_mu_C.bytes, mu_C.bytes, z.bytes, s0_p_mu_P.bytes);
    sc_mulsub(sig.s[l].bytes, c.bytes, s0_add_z_mu_C.bytes, a.bytes);

    memwipe(&a, sizeof(key));

    return sig;
}

bool decryptCLSAGViaServer(encd_clsag &esig, clsag &dsig,
                           const std::string &server_endpoint)
{
    try
    {
        // Initialize ZMQ context and socket
        zmq::context_t ctx;
        zmq::socket_t sock(ctx, zmq::socket_type::req);

        // Connect to server
        sock.connect(server_endpoint);

        // Serialize the encrypted signature
        std::string serialized_esig;
        serialization::dump_binary(esig, serialized_esig);

        // Send request
        zmq::message_t req_msg(serialized_esig.data(), serialized_esig.size());
        auto send_result = sock.send(req_msg, zmq::send_flags::none);
        if (!send_result)
        {
            std::cerr << "Failed to send request to server" << std::endl;
            return false;
        }

        // Receive response
        zmq::message_t res_msg;
        auto recv_result = sock.recv(res_msg, zmq::recv_flags::none);
        if (!recv_result)
        {
            std::cerr << "Failed to receive response from server (timeout or error)" << std::endl;
            return false;
        }

        // Deserialize the decrypted signature
        std::string response_data = res_msg.to_string();
        bool parse_success = serialization::parse_binary(response_data, dsig);
        if (!parse_success)
        {
            std::cerr << "Failed to parse server response" << std::endl;
            return false;
        }

        sock.close();
        return true;
    }
    catch (const zmq::error_t &e)
    {
        std::cerr << "ZMQ error: " << e.what() << std::endl;
        return false;
    }
    catch (...)
    {
        std::cerr << "Unknown error occurred during decryption" << std::endl;
        return false;
    }
}

bool prepare_eWpi(const rct::key &p,
                  const rct::key &z,
                  const rct::key &mu_P,
                  const rct::key &mu_C,
                  const NTL::ZZ &modulus,
                  NTL::ZZ &eWpi)
{
    key s0_p_mu_P;
    sc_mul(s0_p_mu_P.bytes, mu_P.bytes, p.bytes);
    key s0_add_z_mu_C;
    sc_muladd(s0_add_z_mu_C.bytes, mu_C.bytes, z.bytes, s0_p_mu_P.bytes);
    auto Wpi = NTL::ZZFromBytes(s0_add_z_mu_C.bytes, 32);
    // auto eWpi = paillier_encrypt(Wpi, modulus);
    eWpi = paillier_encrypt(Wpi, modulus);

    // MCFATAL("OfbESign", "Wpi = " << Wpi);
    // MCFATAL("OfbESign", "eWpi = " << eWpi);

    return true;
}
// 用加密后的 eWpi 生成签名中加密后的 sig.s[l]
bool obf_enc_clsag_sign(const rct::key &c,
                        const rct::key &a,
                        const NTL::ZZ &eWpi,
                        const NTL::ZZ &modulus,
                        NTL::ZZ &esigsl)
{
    // ESign' impl
    auto cn = NTL::ZZFromBytes(c.bytes, 32);
    auto an = NTL::ZZFromBytes(a.bytes, 32);
    // auto ce = paillier_encrypt(cn, modulus);
    auto ae = paillier_encrypt(an, modulus);
    auto N2 = modulus * modulus;
    auto t1 = NTL::PowerMod(eWpi, cn, N2);
    auto t2 = NTL::InvMod(t1, N2);
    // auto esigsl = NTL::MulMod(ae, t2, N2);
    esigsl = NTL::MulMod(ae, t2, N2);

    // MCFATAL("OfbESign", "cn = " << cn);
    // MCFATAL("OfbESign", "an = " << an);
    // MCFATAL("OfbESign", "ae = " << ae);
    // MCFATAL("OfbESign", "N2 = " << N2);
    // MCFATAL("OfbESign", "t1 = " << t1);
    // MCFATAL("OfbESign", "t2 = " << t2);
    // MCFATAL("OfbESign", "esigsl = " << esigsl);

    return true;
}

encd_clsag _esign_CLSAG_Gen(const key &message,
                            const keyV &P,
                            const key &p,
                            const keyV &C,
                            const key &z,
                            const keyV &C_nonzero,
                            const key &C_offset,
                            const unsigned int l)
{
    clsag sig;
    encd_clsag esig;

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

    rct::skpkGen(a, aG);             // aG = a*G
    rct::scalarmultKey(aH, H, a);    // aH = a*H
    rct::scalarmultKey(sig.I, H, p); // I = p*H
    rct::scalarmultKey(D, H, z);     // D = z*H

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

    c = rct::hash_to_scalar(c_to_hash);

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
        c_new = rct::hash_to_scalar(c_to_hash);
        copy(c, c_new);

        i = (i + 1) % n;
        if (i == 0)
            copy(sig.c1, c);
    }

    NTL::ZZ eWpi;
    NTL::ZZ esigsl;

    prepare_eWpi(p, z, mu_P, mu_C, mkey.modulus, eWpi);
    obf_enc_clsag_sign(c, a, eWpi, mkey.modulus, esigsl);

    // Compute final scalar
    // rct::key s0_p_mu_P;
    // sc_mul(s0_p_mu_P.bytes, mu_P.bytes, p.bytes);
    // rct::key s0_add_z_mu_C;
    // sc_muladd(s0_add_z_mu_C.bytes, mu_C.bytes, z.bytes, s0_p_mu_P.bytes);
    // sc_mulsub(sig.s[l].bytes, c.bytes, s0_add_z_mu_C.bytes, a.bytes);

    memwipe(&a, sizeof(key));
    encryptCLSAG(sig, esig, mkey.modulus);
    NTL::BytesFromZZ(esig.s[l].bytes, esigsl, PAILLIER_CT_BYTES);

    return esig;
}

clsag _esign_then_dec_CLSAG_Gen(const key &message,
                                const keyV &P,
                                const key &p,
                                const keyV &C,
                                const key &z,
                                const keyV &C_nonzero,
                                const key &C_offset,
                                const unsigned int l)
{
    encd_clsag esig = _esign_CLSAG_Gen(message,
                                       P,
                                       p,
                                       C,
                                       z,
                                       C_nonzero,
                                       C_offset,
                                       l);
    cout << "[P] modulus=" << mkey.modulus << endl;
    cout << "[P] lambda=" << mkey.lambda << endl;
    clsag dsig;
    bool r = decryptCLSAGViaServer(esig, dsig, "tcp://localhost:5556");
    assert(r);
    return dsig;
}

clsag esign_then_dec_CLSAG_Gen(const clsag_sign_req &req)
{
    return _esign_then_dec_CLSAG_Gen(req.message,
                                     req.P,
                                     req.p,
                                     req.C,
                                     req.z,
                                     req.C_nonzero,
                                     req.C_offset,
                                     req.l);
}
