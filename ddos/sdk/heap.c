/* Single-threaded native heap. Blocks are in address order within each
 * independent EDOS mapping. FIRST and LAST prevent merges across mappings. */
#include "ddos.h"

enum { FIRST = 1, LAST = 2, USED = 4, PAGE = 4096, ALIGN = 16 };

struct block {
    _Alignas(ALIGN) struct block *prev;
    struct block *next;
    size_t capacity;
    unsigned flags;
};

_Static_assert(ALIGN >= _Alignof(max_align_t), "insufficient allocation alignment");
static struct block *head;

static void *no_memory(void)
{
    errno = 12;
    return NULL;
}

static void split(struct block *b, size_t size)
{
    if (b->capacity - size < sizeof *b + ALIGN)
        return;
    struct block *tail = (void *)((unsigned char *)(b + 1) + size);
    tail->prev = b;
    tail->next = b->next;
    tail->capacity = b->capacity - size - sizeof *tail;
    tail->flags = b->flags & LAST;
    if (tail->next)
        tail->next->prev = tail;
    b->next = tail;
    b->flags &= ~LAST;
    b->capacity = size;
}

void *malloc(size_t size)
{
    if (!size)
        return NULL;
    if (size > PTRDIFF_MAX - sizeof(struct block) - PAGE)
        return no_memory();
    size = (size + ALIGN - 1) & ~(size_t)(ALIGN - 1);
    struct block *b = head;
    while (b && ((b->flags & USED) || b->capacity < size))
        b = b->next;
    if (!b) {
        size_t bytes = (size + sizeof *b + PAGE - 1) & ~(size_t)(PAGE - 1);
        b = ddos_map(bytes);
        if (b == (void *)-1)
            return no_memory();
        b->prev = NULL;
        b->next = head;
        b->capacity = bytes - sizeof *b;
        b->flags = FIRST | LAST;
        if (head)
            head->prev = b;
        head = b;
    }
    split(b, size);
    b->flags |= USED;
    return b + 1;
}

static void merge_next(struct block *b)
{
    struct block *next = b->next;
    b->capacity += sizeof *b + next->capacity;
    b->flags |= next->flags & LAST;
    b->next = next->next;
    if (b->next)
        b->next->prev = b;
}

void free(void *ptr)
{
    if (!ptr)
        return;
    struct block *b = (struct block *)ptr - 1;
    b->flags &= ~USED;
    if (!(b->flags & LAST) && !(b->next->flags & USED))
        merge_next(b);
    if (!(b->flags & FIRST) && !(b->prev->flags & USED)) {
        b = b->prev;
        merge_next(b);
    }
    if (b->flags == (FIRST | LAST)) {
        struct block *prev = b->prev, *next = b->next;
        if (munmap(b, sizeof *b + b->capacity) != 0)
            return;
        if (prev)
            prev->next = next;
        else
            head = next;
        if (next)
            next->prev = prev;
    }
}

void *calloc(size_t count, size_t size)
{
    if (size && count > SIZE_MAX / size)
        return no_memory();
    void *p = malloc(count * size);
    return p ? memset(p, 0, count * size) : NULL;
}

void *realloc(void *ptr, size_t size)
{
    if (!ptr)
        return malloc(size);
    if (!size) {
        free(ptr);
        return NULL;
    }
    struct block *b = (struct block *)ptr - 1;
    if (size <= b->capacity)
        return ptr;
    void *replacement = malloc(size);
    if (replacement) {
        memcpy(replacement, ptr, b->capacity);
        free(ptr);
    }
    return replacement;
}

void *reallocarray(void *ptr, size_t count, size_t size)
{
    if (size && count > SIZE_MAX / size)
        return no_memory();
    return realloc(ptr, count * size);
}
