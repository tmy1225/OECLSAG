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