#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct {
    uint8_t* buffer;
    size_t size;
    size_t offset;
} Arena;

Arena* arena_create(size_t size) {
    Arena* arena = (Arena*)malloc(sizeof(Arena));
    arena->buffer = (uint8_t*)malloc(size);
    arena->size = size;
    arena->offset = 0;
    return arena;
}

void* arena_alloc(Arena* arena, size_t size) {
    size = (size + 7) & ~7;
    // printf("[Parser] Arena allocating %d bytes.\n", size);
    if (arena->offset + size > arena->size) {
        printf("[Parser] Arena out of Memory.\n");
        exit(1);
    }
    void* ptr = arena->buffer + arena->offset;
    arena->offset += size;
    return ptr;
}

void arena_destroy(Arena* arena) {
    free(arena->buffer);
    free(arena);
}

typedef enum {
    MOVE_PTR,
    ADD_VAL,
    OUT_VAL,
    IN_VAL,
    JUMP_FWD,
    JUMP_BCK
} CmdType;

typedef struct {
    CmdType type;
    int16_t val;
    int line;
    int col;
} Token;

Token* tokenize(const char* input, int* token_count, Arena* arena) {
    size_t input_length = strlen(input);
    Token* tokens = (Token*)arena_alloc(arena, input_length * sizeof(Token));
    int index = 0, line = 1, col = 0;
    int bracket = 0;

    for (int i = 0; i < input_length; ++i) {
        char c = input[i];
        ++col;

        CmdType type;
        int16_t val = 0;
        int is_cmd = 1;
        switch (c) {
            case '>':
                if (index > 0 && tokens[index - 1].type == MOVE_PTR) {
                    if (++tokens[index - 1].val == 0) {
                        --index;
                    }
                    is_cmd = 0;
                } else {
                    type = MOVE_PTR;
                    val = 1;
                }
                break;
            case '<':
                if (index > 0 && tokens[index - 1].type == MOVE_PTR) {
                    if (--tokens[index - 1].val == 0) {
                        --index;
                    }
                    is_cmd = 0;
                } else {
                    type = MOVE_PTR;
                    val = -1;
                }
                break;
            case '+':
                if (index > 0 && tokens[index - 1].type == ADD_VAL) {
                    if (++tokens[index - 1].val == 0) {
                        --index;
                    }
                    is_cmd = 0;
                } else {
                    type = ADD_VAL;
                    val = 1;
                }
                break;
            case '-':
                if (index > 0 && tokens[index - 1].type == ADD_VAL) {
                    if (--tokens[index - 1].val == 0) {
                        --index;
                    }
                    is_cmd = 0;
                } else {
                    type = ADD_VAL;
                    val = -1;
                }
                break;
            case '.': type = OUT_VAL; break;
            case ',': type = IN_VAL; break;
            case '[':
                type = JUMP_FWD;
                ++bracket;
                break;
            case ']':
                type = JUMP_BCK;
                if (bracket == 0) {
                    printf("[Parser] Unmatched ']' at line %d, col %d.\n", line, col);
                    exit(1);
                }
                --bracket;
                break;
            case '\n':
                ++line;
                col = 0;
                is_cmd = 0;
                break;
            default: is_cmd = 0; break;
        }

        if (is_cmd) {
            tokens[index].type = type;
            tokens[index].val = val;
            tokens[index].line = line;
            tokens[index].col = col;
            ++index;
        }
    }

    if (bracket != 0) {
        printf("[Parser] Unmatched '[' at EOF.\n");
        exit(1);
    }

    *token_count = index;
    return tokens;
}

typedef enum {
    NODE_COMMAND,
    NODE_LOOP,
} NodeType;

typedef struct ASTNode {
    NodeType type;
    Token token;
    struct ASTNode* first_child;
    struct ASTNode* last_child;
    struct ASTNode* next_sibling;
} ASTNode;

ASTNode* parse(Token* tokens, int token_length, int* index, Arena* arena) {
    ASTNode* root = (ASTNode*)arena_alloc(arena, sizeof(ASTNode));
    root->type = NODE_LOOP;
    root->first_child = NULL;
    root->last_child = NULL;
    root->next_sibling = NULL;

    while (*index < token_length) {
        Token t = tokens[(*index)++];

        if (t.type == JUMP_FWD) {
            if (!root->last_child) {
                root->last_child = parse(tokens, token_length, index, arena);
                root->first_child = root->last_child;
            } else {
                root->last_child->next_sibling = parse(tokens, token_length, index, arena);
                root->last_child = root->last_child->next_sibling;
            }
        } else if (t.type == JUMP_BCK) {
            return root;
        } else {
            if ((t.type == MOVE_PTR || t.type == ADD_VAL) && t.val == 0) {
                continue;
            }
            ASTNode* leaf = (ASTNode*)arena_alloc(arena, sizeof(ASTNode));
            leaf->type = NODE_COMMAND;
            leaf->token = t;
            if (!root->last_child) {
                root->last_child = leaf;
                root->first_child = leaf;
            } else {
                root->last_child->next_sibling = leaf;
                root->last_child = leaf;
            }
        }
    }

    return root;
}

typedef enum {
    IR_MOVE_PTR,
    IR_ADD_VAL,
    IR_OUT_VAL,
    IR_IN_VAL,
    IR_JUMP_FWD,
    IR_JUMP_BCK,
} IRType;