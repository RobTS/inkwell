/* Regressions for the library's untrusted metadata, cover cache and deletion. */
#define main books_main
#include "../ui/books.c"
#undef main

static void require(int condition, const char *label) {
    if (!condition) { fprintf(stderr, "FAIL: %s\n", label); exit(1); }
}
static void put32(unsigned char *p, unsigned n) {
    p[0] = n >> 24; p[1] = n >> 16; p[2] = n >> 8; p[3] = n;
}
static void write_file(const char *path, const void *data, size_t len) {
    FILE *f = fopen(path, "wb");
    require(f != 0, "open fixture");
    require(fwrite(data, 1, len, f) == len && fclose(f) == 0, "write fixture");
}

int main(int argc, char **argv) {
    require(argc == 2, "scratch directory");
    char path[512], other[512], title[200], author[120];
    unsigned char mobi[300] = {0}, *r = mobi + 100;
    memcpy(mobi + 60, "BOOKMOBI", 8);
    mobi[77] = 2;
    put32(mobi + 78, 100);
    put32(mobi + 86, 300);
    memcpy(r + 16, "MOBI", 4);
    put32(r + 20, 132);
    put32(r + 28, 65001);
    put32(r + 0x80, 0x40);
    unsigned char *exth = r + 148;
    memcpy(exth, "EXTH", 4);
    put32(exth + 4, 38);
    put32(exth + 8, 2);
    put32(exth + 12, 503); put32(exth + 16, 13); memcpy(exth + 20, "Title", 5);
    put32(exth + 25, 100); put32(exth + 29, 13); memcpy(exth + 33, "Alice", 5);
    snprintf(path, sizeof path, "%s/book.mobi", argv[1]);
    write_file(path, mobi, sizeof mobi);
    mobi_meta(path, title, sizeof title, author, sizeof author);
    require(!strcmp(title, "Title") && !strcmp(author, "Alice"), "valid EXTH metadata");
    put32(r + 20, 0xffffffec);
    write_file(path, mobi, sizeof mobi);
    mobi_meta(path, title, sizeof title, author, sizeof author);
    require(!title[0] && !author[0], "overflowing MOBI header rejected");

    image im = {0, 0, 0};
    snprintf(path, sizeof path, "%s/cover.pgm", argv[1]);
    const unsigned char pgm[] = "P5\n2 1\n255\n\x00\xff";
    write_file(path, pgm, sizeof pgm - 1);
    require(!read_pgm(path, &im) && im.w == 2 && im.h == 1 && im.px[1] == 255, "valid PGM");
    const char huge[] = "P5\n1000000 1000000\n255\n";
    write_file(path, huge, sizeof huge - 1);
    require(read_pgm(path, &im) < 0, "oversized PGM rejected");
    require(im.w == 2 && im.h == 1 && im.px[1] == 255, "failed read keeps previous image");
    free(im.px);

    require(!mkdir(DOCS, 0755) && !mkdir(STATE_DIR, 0755), "test directories");
    snprintf(path, sizeof path, DOCS "/book.epub");
    write_file(path, "book", 4);
    snprintf(other, sizeof other, DOCS "/book.sdr");
    require(!mkdir(other, 0755), "other reader sidecar");
    char state[600];
    state_path(path, ".txt", state, sizeof state);
    require(!book_finished(path), "unopened book is unfinished by default");
    require(!set_finished(path, 1) && book_finished(path) && access(state, F_OK), "unopened book can be marked without creating reading state");
    require(!set_finished(path, 0) && !book_finished(path), "mark unfinished clears the marker");
    book saved = {0}, restored = {0};
    snprintf(saved.path, sizeof saved.path, "%s", path);
    saved.page = 12; saved.pages = 100; saved.em = 30; saved.nmarks = 1; saved.marks[0] = 7;
    require(!save_book(&saved), "save existing progress");
    require(!set_finished(path, 1) && book_finished(path), "existing book can be marked finished");
    load_state(path, &restored);
    require(restored.page == 12 && restored.pages == 100 && restored.em == 30 && restored.nmarks == 1 && restored.marks[0] == 7,
            "marking finished preserves page, layout and bookmarks");
    entry e = {0};
    snprintf(e.path, sizeof e.path, "%s", path);
    e.b = restored; e.finished = book_finished(path);
    char sub[48];
    book_sub(&e, sub, sizeof sub);
    require(strstr(sub, "Finished") != NULL, "finished status in list and covers");
    require(!set_finished(path, 0) && !book_finished(path), "existing book can be marked unfinished");
    e.finished = book_finished(path);
    book_sub(&e, sub, sizeof sub);
    require(strstr(sub, "13%") != NULL, "unfinished status shows saved progress");
    require(!set_finished(path, 1), "restore marker for deletion test");
    require(!delete_book(path) && access(path, F_OK) && access(state, F_OK) && !book_finished(path), "book, Inkwell state and status removed");
    require(!access(other, F_OK), "other reader sidecar kept");
    snprintf(other, sizeof other, "%s/escape.epub", argv[1]);
    write_file(other, "keep", 4);
    snprintf(path, sizeof path, DOCS "/linked");
    require(!symlink(argv[1], path), "symlink fixture");
    snprintf(path, sizeof path, DOCS "/linked/escape.epub");
    require(delete_book(path) < 0 && !access(other, F_OK), "outside documents rejected");
    puts("books-library: ok");
    return 0;
}
