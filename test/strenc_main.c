#include <stdio.h>
#include <string.h>

// Test string encryption
// These strings should be encrypted in the binary and decrypted at runtime

const char *secret_message = "This is a secret message!";
const char *api_key = "sk-1234567890abcdef";
const char *password = "SuperSecretPassword123";

// Multiple strings in an array
const char *messages[] = {
    "First hidden message",
    "Second hidden message",
    "Third hidden message"
};

// Function that uses strings
void print_secrets(void) {
    printf("Secret: %s\n", secret_message);
    printf("API Key: %s\n", api_key);
    printf("Password: %s\n", password);
}

void print_messages(void) {
    for (int i = 0; i < 3; i++) {
        printf("Message %d: %s\n", i + 1, messages[i]);
    }
}

// Function with inline strings
void inline_strings(void) {
    printf("Inline string 1: %s\n", "Hello from inline!");
    printf("Inline string 2: %s\n", "Another inline string");
}

int check_password(const char *input) {
    return strcmp(input, password) == 0;
}

int main(int argc, char *argv[]) {
    printf("=== String Encryption Test ===\n\n");

    print_secrets();
    printf("\n");

    print_messages();
    printf("\n");

    inline_strings();
    printf("\n");

    // Test password check
    if (argc > 1) {
        if (check_password(argv[1])) {
            printf("Password correct!\n");
        } else {
            printf("Password incorrect!\n");
        }
    } else {
        printf("Usage: %s <password>\n", argv[0]);
        printf("Hint: The password is in the binary (but encrypted)!\n");
    }

    return 0;
}
