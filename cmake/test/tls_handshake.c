/*
 * Copyright 2026 - Cambrionix Ltd
 *
 * Licensed under the Apache License 2.0 (the "License").  You may not use
 * this file except in compliance with the License.  You can obtain a copy
 * in the file LICENSE in the source distribution or at
 * https://www.openssl.org/source/license.html
 */

#include <stdio.h>
#include <string.h>

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

static int fail(const char *what)
{
    fprintf(stderr, "FAIL: %s\n", what);
    ERR_print_errors_fp(stderr);
    return 0;
}

static X509 *make_certificate(EVP_PKEY *key)
{
    X509 *cert = X509_new();
    X509_NAME *name;

    if (cert == NULL)
        return NULL;

    ASN1_INTEGER_set(X509_get_serialNumber(cert), 1);
    X509_gmtime_adj(X509_getm_notBefore(cert), 0);
    X509_gmtime_adj(X509_getm_notAfter(cert), 3600);
    X509_set_pubkey(cert, key);
    name = X509_get_subject_name(cert);
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, (const unsigned char *)"localhost", -1, -1, 0);
    X509_set_issuer_name(cert, name);
    if (X509_sign(cert, key, EVP_sha256()) == 0) {
        X509_free(cert);
        return NULL;
    }

    return cert;
}

static SSL_CTX *make_context(const SSL_METHOD *method)
{
    SSL_CTX *ctx = SSL_CTX_new(method);

    if (ctx == NULL)
        return NULL;

    if (!SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION)
        || !SSL_CTX_set1_groups_list(ctx, "X25519MLKEM768:X25519:P-256")) {
        SSL_CTX_free(ctx);
        return NULL;
    }

    return ctx;
}

static int handshake(SSL *client, SSL *server)
{
    int client_done = 0;
    int server_done = 0;
    int round;

    for (round = 0; round < 100 && !(client_done && server_done); round++) {
        if (!client_done) {
            int ret = SSL_do_handshake(client);

            if (ret == 1)
                client_done = 1;
            else if (SSL_get_error(client, ret) != SSL_ERROR_WANT_READ)
                return 0;
        }

        if (!server_done) {
            int ret = SSL_do_handshake(server);

            if (ret == 1)
                server_done = 1;
            else if (SSL_get_error(server, ret) != SSL_ERROR_WANT_READ)
                return 0;
        }

    }

    return client_done && server_done;
}

static int run(void)
{
    EVP_PKEY *key = NULL;
    X509 *cert = NULL;
    SSL_CTX *client_ctx = NULL;
    SSL_CTX *server_ctx = NULL;
    SSL *client = NULL;
    SSL *server = NULL;
    BIO *client_bio = NULL;
    BIO *server_bio = NULL;
    const char *group;
    int ok = 0;

    printf("%s\n%s\n", OpenSSL_version(OPENSSL_VERSION), OpenSSL_version(OPENSSL_DIR));

    if ((key = EVP_EC_gen("P-256")) == NULL) {
        ok = fail("generate key");
        goto end;
    }

    if ((cert = make_certificate(key)) == NULL) {
        ok = fail("create certificate");
        goto end;
    }

    client_ctx = make_context(TLS_client_method());
    server_ctx = make_context(TLS_server_method());
    if (client_ctx == NULL || server_ctx == NULL) {
        ok = fail("create contexts");
        goto end;
    }

    if (!SSL_CTX_use_certificate(server_ctx, cert) || !SSL_CTX_use_PrivateKey(server_ctx, key)) {
        ok = fail("load server certificate");
        goto end;
    }

    client = SSL_new(client_ctx);
    server = SSL_new(server_ctx);
    if (client == NULL || server == NULL || !BIO_new_bio_pair(&client_bio, 0, &server_bio, 0)) {
        ok = fail("create connections");
        goto end;
    }

    SSL_set_bio(client, client_bio, client_bio);
    SSL_set_bio(server, server_bio, server_bio);
    client_bio = server_bio = NULL;
    SSL_set_connect_state(client);
    SSL_set_accept_state(server);

    if (!handshake(client, server)) {
        ok = fail("handshake");
        goto end;
    }

    if (SSL_version(client) != TLS1_3_VERSION) {
        ok = fail("negotiated protocol is not TLS 1.3");
        goto end;
    }

    group = SSL_group_to_name(client, (int)SSL_get_negotiated_group(client));
    printf("%s %s\n", SSL_get_version(client), group != NULL ? group : "(none)");
    if (group == NULL || strcmp(group, "X25519MLKEM768") != 0) {
        ok = fail("negotiated group is not X25519MLKEM768");
        goto end;
    }

    ok = 1;

end:
    SSL_free(client);
    SSL_free(server);
    BIO_free(client_bio);
    BIO_free(server_bio);
    SSL_CTX_free(client_ctx);
    SSL_CTX_free(server_ctx);
    X509_free(cert);
    EVP_PKEY_free(key);
    return ok;
}

int main(void)
{
    if (!run())
        return 1;

    printf("PASS\n");
    return 0;
}
