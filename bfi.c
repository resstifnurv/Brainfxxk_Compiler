#include "parser.h"

typedef struct {
    uint8_t* cells;
    uint16_t ptr;
} BFVM;

void execute(ASTNode* node, BFVM* vm) {
    if (!node) {
        return ;
    }
    if (node->type == NODE_COMMAND) {
        switch (node->token.type) {
            case INC_PTR:
                vm->ptr++;
                if (vm->ptr >= 30000) {
                    printf("[Interpreter] Pointer out of bounds at line %d, col %d.\n", node->token.line, node->token.col);
                    exit(1);
                }
                break;
            case DEC_PTR:
                vm->ptr--;
                if (vm->ptr < 0) {
                    printf("[Interpreter] Pointer out of bounds at line %d, col %d.\n", node->token.line, node->token.col);
                    exit(1);
                }
                break;
            case INC_VAL:
                vm->cells[vm->ptr]++;
                break;
            case DEC_VAL:
                vm->cells[vm->ptr]--;
                break;
            case OUT_VAL:
                putchar(vm->cells[vm->ptr]);
                break;
            case IN_VAL:
                vm->cells[vm->ptr] = getchar();
                break;
        }
    } else if (node->type == NODE_LOOP) {
        while (vm->cells[vm->ptr]) {
            execute(node->first_child, vm);
        }
    }
    execute(node->next_sibling, vm);
}

char* read_from_file(const char* filename, Arena* arena) {
    FILE* file = fopen(filename, "r");
    if (!file) {
        printf("[Interpreter] Failed to open file %s.\n", filename);
        exit(1);
    }

    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    char* buffer = (char*)arena_alloc(arena, file_size + 1);
    if (buffer) {
        fread(buffer, 1, file_size, file);
        buffer[file_size] = '\0';
    } else {
        printf("[Interpreter] Failed to allocate memory for file %s.\n", filename);
        exit(1);
    }

    fclose(file);
    return buffer;
}

int main(int argc, char** argv) {
    Arena* arena = arena_create(1024 * 1024); // 1MB arena
    BFVM vm;
    vm.cells = (uint8_t*)arena_alloc(arena, 30000 * sizeof(uint8_t));
    vm.ptr = 0;

    // printf("[Interpreter] BFVM initialized.\n");

    char* source_code = NULL;
    if (argc > 1) {
        source_code = read_from_file(argv[1], arena);
    } else {
        printf("[Interpreter] No source file provided.\n");
        exit(1);
    }

    int token_count = 0;
    Token* tokens = tokenize(source_code, &token_count, arena);
    // printf("[Interpreter] Tokenized %d tokens.\n", token_count);

    int index = 0;
    ASTNode* ast = parse(tokens, token_count, &index, arena);
    // printf("[Interpreter] Parsed AST with %d nodes.\n", index);

    execute(ast->first_child, &vm);

    arena_destroy(arena);
    return 0;
}