#include "prx/libSceLibreSsl/libSceLibreSsl.hpp"
#include "prx/libc/include/ApplicationHeap.hpp"
#include "prx/libc/include/Shutdown.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void TestBioPrintf() {
    LibreSsl::Bio* bio = BIO_new_nid_postfix(BIO_s_mem_nid_postfix());
    Require(bio != nullptr, "BIO_new mem failed");
    const int n1 = BIO_printf_nid_postfix(bio, "hello %s %d", "ps5", 2026);
    Require(n1 == 14, "BIO_printf small length mismatch");

    std::string big(1400, 'A');
    const int n2 = BIO_printf_nid_postfix(bio, ":%s!", big.c_str());
    Require(n2 == 1402, "BIO_printf large length mismatch");

    char* data = nullptr;
    const auto total = BIO_ctrl_nid_postfix(bio, 3, 0, &data);
    Require(total == 1416 && data != nullptr, "BIO_get_mem_data mismatch");
    Require(std::memcmp(data, "hello ps5 2026:", 15) == 0 && data[1415] == '!', "BIO_printf content mismatch");
    Require(BIO_printf_nid_postfix(nullptr, "x") == -1, "BIO_printf null bio should fail");
    Require(BIO_printf_nid_postfix(bio, nullptr) == -1, "BIO_printf null fmt should fail");
    BIO_free_nid_postfix(bio);
}

void TestEcPrivateKey() {
    EcKey* generated = EC_KEY_new_by_curve_name_nid_postfix(415);
    Require(generated != nullptr, "EC_KEY_new_by_curve_name failed");
    Require(EC_KEY_get0_private_key_nid_postfix(generated) == nullptr, "initial private key must be null");
    Require(EC_KEY_generate_key_nid_postfix(generated) == 1, "EC_KEY_generate_key failed");
    const Bignum* priv = EC_KEY_get0_private_key_nid_postfix(generated);
    Require(priv != nullptr && BN_num_bits_nid_postfix(priv) > 0, "EC_KEY_get0_private_key failed");
    const EcPoint* pub = EC_KEY_get0_public_key_nid_postfix(generated);
    Require(pub != nullptr, "EC_KEY_get0_public_key failed");

    EcKey* cloned = EC_KEY_new_by_curve_name_nid_postfix(415);
    Require(cloned != nullptr, "cloned EC_KEY alloc failed");
    Require(EC_KEY_set_private_key_nid_postfix(cloned, priv) == 1, "EC_KEY_set_private_key failed");
    Require(EC_KEY_set_public_key_nid_postfix(cloned, pub) == 1, "EC_KEY_set_public_key failed");
    Require(EC_KEY_check_key_nid_postfix(cloned) == 1, "EC_KEY_check_key failed on cloned key");

    std::array<unsigned char, 32> digest{};
    digest[0] = 0x5a;
    digest[31] = 0xa5;
    std::vector<unsigned char> sig(static_cast<std::size_t>(ECDSA_size_nid_postfix(cloned)));
    unsigned int sigLen = 0;
    Require(ECDSA_sign_nid_postfix(0, digest.data(), static_cast<int>(digest.size()), sig.data(), &sigLen, cloned) == 1,
            "ECDSA_sign with imported private key failed");
    Require(ECDSA_verify_nid_postfix(0, digest.data(), static_cast<int>(digest.size()), sig.data(), static_cast<int>(sigLen), generated) == 1,
            "ECDSA_verify mismatch");

    Require(EC_KEY_set_private_key_nid_postfix(cloned, nullptr) == 0, "clearing private key should return 0");
    Require(EC_KEY_get0_private_key_nid_postfix(cloned) == nullptr, "cleared private key must be null");

    EC_KEY_free_nid_postfix(cloned);
    EC_KEY_free_nid_postfix(generated);
}

void TestSslContextAndConnection() {
    LibreSslCtx* ctx = SSL_CTX_new_nid_postfix(TLS_client_method_nid_postfix());
    Require(ctx != nullptr, "SSL_CTX_new failed");

    const unsigned char alpn[] = {2, 'h', '2', 8, 'h', 't', 't', 'p', '/', '1', '.', '1'};
    Require(SSL_CTX_set_alpn_protos_nid_postfix(ctx, alpn, sizeof(alpn)) == 0, "SSL_CTX_set_alpn_protos failed");
    Require(ctx->internal->alpnClientProtoListLen == sizeof(alpn), "ALPN length mismatch");
    Require(std::memcmp(ctx->internal->alpnClientProtoList, alpn, sizeof(alpn)) == 0, "ALPN bytes mismatch");
    Require(SSL_CTX_set_alpn_protos_nid_postfix(ctx, nullptr, 0) == 1, "ALPN empty should fail");

    Require(SSL_CTX_set1_groups_list_nid_postfix(ctx, "X25519:P-256:secp384r1:P-521") == 1,
            "SSL_CTX_set1_groups_list failed");
    Require(ctx->internal->tlsextSupportedgroupsLength == 4, "groups length mismatch");
    Require(ctx->internal->tlsextSupportedgroups[0] == 29 && ctx->internal->tlsextSupportedgroups[1] == 23 &&
            ctx->internal->tlsextSupportedgroups[2] == 24 && ctx->internal->tlsextSupportedgroups[3] == 25,
            "groups IDs mismatch");
    Require(SSL_CTX_set1_groups_list_nid_postfix(ctx, "P-256:not-a-curve") == 0, "invalid group should fail");
    Require(ctx->internal->tlsextSupportedgroupsLength == 4, "failed groups update must preserve prior list");
    Require(SSL_CTX_ctrl_nid_postfix(ctx, 92, 0, const_cast<char*>("prime256v1:P-384")) == 1,
            "SSL_CTX_ctrl SetGroupsList failed");
    Require(ctx->internal->tlsextSupportedgroupsLength == 2 && ctx->internal->tlsextSupportedgroups[0] == 23 &&
            ctx->internal->tlsextSupportedgroups[1] == 24,
            "SetGroupsList ctrl IDs mismatch");

    LibreSslSsl* ssl = SSL_new_nid_postfix(ctx);
    Require(ssl != nullptr, "SSL_new failed");

    LibreSslX509VerifyParam* param = SSL_get0_param_nid_postfix(ssl);
    Require(param != nullptr && param == ssl->param, "SSL_get0_param mismatch");
    Require(X509_VERIFY_PARAM_set1_ip_asc_nid_postfix(param, "127.0.0.1") == 1, "verify param ip set failed");

    Require(SSL_get_servername_nid_postfix(ssl, 0) == nullptr, "initial servername must be null");
    Require(SSL_ctrl_nid_postfix(ssl, 55, 0, const_cast<char*>("example.emare.dev")) == 1, "set tlsext hostname failed");
    const char* servername = SSL_get_servername_nid_postfix(ssl, 0);
    Require(servername != nullptr && std::strcmp(servername, "example.emare.dev") == 0, "SSL_get_servername mismatch");
    Require(SSL_get_servername_nid_postfix(ssl, 1) == nullptr, "non-hostname type must return null");

    LibreSsl::Bio* rbio = BIO_new_nid_postfix(BIO_s_mem_nid_postfix());
    LibreSsl::Bio* wbio = BIO_new_nid_postfix(BIO_s_mem_nid_postfix());
    SSL_set_bio_nid_postfix(ssl, rbio, wbio);
    Require(SSL_get_rbio_nid_postfix(ssl) == rbio && SSL_get_wbio_nid_postfix(ssl) == wbio, "SSL_set_bio mismatch");

    SSL_free_nid_postfix(ssl);
    SSL_CTX_free_nid_postfix(ctx);
}

}

int main() {
    try {
        ApplicationHeapInitialize_nid_no_patch(ApplicationEmptyProcessParameters_nid_no_patch());
        TestBioPrintf();
        TestEcPrivateKey();
        TestSslContextAndConnection();
        LibcRunShutdown_nid_postfix();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        try { LibcRunShutdown_nid_postfix(); }
        catch (...) {}
        return 1;
    }
}
