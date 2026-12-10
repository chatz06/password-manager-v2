#include "../include/encryption.h"
#include "../include/hash_table.h"
#include "../include/storage.h"
#include <sodium.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void free_table(HashTable *table)
{
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        Node *node = table->buckets[i];
        while (node != NULL)
        {
            Node *next = node->next;
            free(node->entry->service);
            free(node->entry->email);
            free(node->entry->username);
            free(node->entry->password);
            free(node->entry);
            free(node);
            node = next;
        }
    }
}

int main(void)
{
    const char *master_password = "StorageTestMasterPassword";
    HashTable table = {0};
    HashTable reopened_table = {0};
    PasswordEntry first = {
        "first-service",
        "first@example.com",
        "first-user",
        "first-secret"
    };
    PasswordEntry second = {
        "second-service",
        "second@example.com",
        "second-user",
        "second-secret"
    };
    unsigned char salt[crypto_pwhash_SALTBYTES];
    unsigned char reopened_salt[crypto_pwhash_SALTBYTES];
    unsigned char key[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
    unsigned char reopened_key[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
    int result = 1;

    if (encryption_init() != 0 ||
        encryption_generate_salt(salt) != 0 ||
        encryption_derive_key(master_password, salt, key) != 0)
    {
        fprintf(stderr, "Failed to initialize storage test encryption.\n");
        goto cleanup;
    }

    if (hash_table_insert(&table, &first) != 1 ||
        storage_save(&table, salt, key) != 1 ||
        hash_table_insert(&table, &second) != 1 ||
        storage_save(&table, salt, key) != 1)
    {
        fprintf(stderr, "Failed to save vault more than once.\n");
        goto cleanup;
    }

    if (storage_open(
            &reopened_table,
            master_password,
            reopened_salt,
            reopened_key
        ) != 1)
    {
        fprintf(stderr, "Failed to reopen vault after replacing it.\n");
        goto cleanup;
    }

    PasswordEntry *reopened_first =
        hash_table_search(&reopened_table, "first-service");
    PasswordEntry *reopened_second =
        hash_table_search(&reopened_table, "second-service");

    if (reopened_first == NULL || reopened_second == NULL ||
        strcmp(reopened_first->password, "first-secret") != 0 ||
        strcmp(reopened_second->password, "second-secret") != 0)
    {
        fprintf(stderr, "Vault contents did not survive replacement.\n");
        goto cleanup;
    }

    result = 0;
    puts("Repeated vault save and reopen passed.");

cleanup:
    sodium_memzero(key, sizeof(key));
    sodium_memzero(reopened_key, sizeof(reopened_key));
    free_table(&reopened_table);
    remove("vault.tmp");
    remove("vault.dat");
    return result;
}
