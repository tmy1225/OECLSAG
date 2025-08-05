#pragma once

#include <NTL/ZZ.h>
#include <NTL/ZZ_pXFactoring.h>

// #define PAILLIER_BITS 1024
// #define PAILLIER_BITS 2048
#define PAILLIER_BITS 3072
#define PAILLIER_CT_BYTES (2 * PAILLIER_BITS / 8)

NTL::ZZ paillier_encrypt(const NTL::ZZ &message, const NTL::ZZ &modulus);
NTL::ZZ paillier_decrypt(const NTL::ZZ &ciphertext, const NTL::ZZ &modulus, const NTL::ZZ &lambda);

// l = 2^252 + 27742317777372353535851937790883648493.
const NTL::ZZ ed25519L = NTL::power(NTL::ZZ(2), 252) + NTL::conv<NTL::ZZ>("27742317777372353535851937790883648493");

class Paillier
{
public:
    /* Completely generate everything, from scratch */
    Paillier();
    Paillier(const NTL::ZZ &modulus, const NTL::ZZ &lambda);
    // Paillier(path to public key, path to private key).

    /* Paillier encryption function. Takes in a message from the
     * integers modulo n (Paillier.modulus) and returns a message in
     * the integers modulo n**2.
     *
     * Parameters
     * ==========
     * NTL::ZZ message : The message to encrypt, as a number.
     *
     * Returns
     * =======
     * NTL:ZZ ciphertext : The encyrpted message.
     */
    NTL::ZZ encrypt(const NTL::ZZ &message);

    /* Paillier encryption function with provided randomness, if user
     * wants to provide their own randomness.
     *
     * Random number should be coprime to modulus.
     *
     * Parameters
     * ==========
     * NTL::ZZ message : The message to encrypt, as a number.
     * NTL::ZZ random : The random mask.
     *
     * Returns
     * =======
     * NTL:ZZ ciphertext : The encyrpted message.
     */
    NTL::ZZ encrypt(const NTL::ZZ &message, const NTL::ZZ &random);

    /* Paillier decryption function. Takes in a cipertext from Z mod
     * n**2 and returns a message in the Z mod n.
     *
     * Parameters
     * ==========
     * NTL::ZZ cipertext : The encrypted message.
     *
     * Returns
     * =======
     * NTL::ZZ message : The original message.
     */
    NTL::ZZ decrypt(const NTL::ZZ &ciphertext);

    /* modulus = pq, where p and q are primes */
    NTL::ZZ modulus;
    NTL::ZZ generator;
    NTL::ZZ lambda;
    NTL::ZZ lambdaInverse;

private:
    /* The L function in the paillier cryptosystem.  See
     * <https://en.wikipedia.org/wiki/Paillier_cryptosystem> for more
     * details.
     *
     * Parameters
     * ==========
     * NTL::ZZ x : The argument to L.
     * NTL::ZZ n : The paillier modulus.
     *
     * Returns
     * =======
     * NTL::ZZ result : (x - 1) / n
     */
    NTL::ZZ L_function(const NTL::ZZ &n) { return (n - 1) / modulus; }

    void GenPrimePair(NTL::ZZ &p, NTL::ZZ &q, long keyLength);
};
