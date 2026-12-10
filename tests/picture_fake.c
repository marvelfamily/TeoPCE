#include "card_io.h"
#include "main.h"
#include "picture.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "failed %s:%d: %s\n", __FILE__, __LINE__, #x); \
    return 1; } } while (0)

typedef struct {
    u8 x;
    u8 y;
    u8 palette;
    u16 tile;
} TileRecord;

static u8 source[13958], loaded[13824];
static u16 color_indices[32], color_values[32], load_tiles[36];
static u32 read_lengths[37], reported_size, readable_size, position;
static TileRecord mapped[432];
static const char *expected_path;
static unsigned int opens, closes, reads, colors, loads, maps, invalid;
static unsigned int missing_file, fail_read;
static u8 close_error, opened;
static unsigned int palette_batches;

static void reset_fake(void) {
    card_io_boot(); /* New isolated SDK-handle fixture: simulated power-on. */
    u16 i, value;
    for (i = 0; i < 3550; ++i) source[i] = (u8)(i * 37 + 11);
    for (i = 0; i < 16; ++i) {
        value = (u16)(0x100 + i * 3);
        source[i * 2] = (u8)value;
        source[i * 2 + 1] = (u8)(value >> 8);
    }
    memset(loaded, 0, sizeof(loaded));
    memset(mapped, 0, sizeof(mapped));
    memset(read_lengths, 0, sizeof(read_lengths));
    reported_size = readable_size = 3488;
    position = 0;
    opens = closes = reads = colors = loads = maps = invalid = 0;
    missing_file = fail_read = 0;
    close_error = opened = 0;palette_batches=0;
    expected_path = "teo-menu2/art/000007-c.bin";
}

u8 ed_cmd_file_open(u8 *path, u8 mode) {
    ++opens;
    if (mode != FA_READ || opened) { ++invalid; return 0x50; }
    if (missing_file) return 0x41;
    if (strcmp((const char *)path, expected_path)) { ++invalid; return 0x42; }
    opened = 1;
    position = 0;
    return 0;
}

u8 ed_cmd_file_close(void) {
    ++closes;
    if (!opened) ++invalid;
    opened = 0;
    return close_error;
}

u32 ed_cmd_file_available(void) {
    if (!opened) ++invalid;
    return reported_size;
}

u8 ed_cmd_file_read(void *dest, u32 length) {
    if (!opened || reads >= 37) { ++invalid; return 0x50; }
    read_lengths[reads++] = length;
    if (fail_read == reads) return 0x52;
    if (length > readable_size - position) return 0x53;
    memcpy(dest, source + position, (size_t)length);
    position += length;
    return 0;
}

void gVsync(void) {}

void gSetColor(u16 index, u16 value) {
    if (!opened || colors >= 32) { ++invalid; return; }
    color_indices[colors] = index;
    color_values[colors++] = value;
}

void gLoadPalette(u16 first,const u8 *data,u8 count) {
    u8 i;
    ++palette_batches;
    if(palette_batches!=1 || (count!=16 && count!=32) || colors) ++invalid;
    for(i=0;i<count;++i)gSetColor(first+i,(u16)data[2*i]|((u16)data[2*i+1]<<8));
}

void gLoadTileData(u16 tile, const u8 *data, u16 length) {
    if (!opened || loads >= 36 || length != 384) { ++invalid; return; }
    load_tiles[loads] = tile;
    memcpy(loaded + loads * 384, data, 384);
    ++loads;
}

void gDrawTile(u8 x, u8 y, u16 tile, u8 palette) {
    if (opened || maps >= 432) { ++invalid; return; }
    mapped[maps].x = x;
    mapped[maps].y = y;
    mapped[maps].tile = tile;
    mapped[maps++].palette = palette;
}

static int valid_images(void) {
    u8 slot, row, col, x, y, which;
    u16 base, at, i;
    for (slot = 0; slot < 6; ++slot) {
        reset_fake();
        which = slot & 1;
        expected_path = which ? "teo-menu2/art/000007-s.bin" : "teo-menu2/art/000007-c.bin";
        x = slot == 5 ? 28 : 0;
        y = slot == 5 ? 19 : 0;
        CHECK(picture_draw(7, which, slot, x, y) == 0);
        CHECK(opens == 1 && closes == 1 && !opened && !invalid);
        CHECK(reads == 10 && read_lengths[0] == 32);
        for (i = 1; i < 10; ++i) CHECK(read_lengths[i] == 384);
        CHECK(position == 3488);
        CHECK(colors == 16 && loads == 9 && maps == 108 && palette_batches==1);
        CHECK(!memcmp(loaded, source + 32, 3456));
        base = (u16)(512 + slot * 108);
        for (i = 0; i < 16; ++i) {
            CHECK(color_indices[i] == (u16)(64 + slot * 32 + i));
            CHECK(color_values[i] == (u16)(0x100 + i * 3));
        }
        for (row = 0; row < 9; ++row) {
            CHECK(load_tiles[row] == (u16)(base + row * 12));
            for (col = 0; col < 12; ++col) {
                at = (u16)(row * 12 + col);
                CHECK(mapped[at].x == x + col && mapped[at].y == y + row);
                CHECK(mapped[at].tile == (u16)(base + at));
                CHECK(mapped[at].palette == 4 + slot * 2);
            }
        }
    }
    reset_fake();
    expected_path = "teo-menu2/art/065535-s.bin";
    CHECK(picture_draw(65535, 1, 0, 1, 1) == 0);
    CHECK(!invalid && maps == 108 && closes == 1);
    return 0;
}

static int invalid_arguments(void) {
    reset_fake();
    CHECK(picture_draw(7, 2, 0, 0, 0) == 0xe0);
    CHECK(picture_draw(7, 0, 6, 0, 0) == 0xe0);
    CHECK(picture_draw(7, 0, 0, 29, 0) == 0xe0);
    CHECK(picture_draw(7, 0, 0, 0, 20) == 0xe0);
    CHECK(picture_draw(7, 0, 255, 255, 255) == 0xe0);
    CHECK(opens == 0 && closes == 0 && reads == 0);
    CHECK(colors == 0 && loads == 0 && maps == 0 && !invalid);
    return 0;
}

static int missing_image(void) {
    reset_fake();
    missing_file = 1;
    CHECK(picture_draw(7, 0, 0, 0, 0) == 0x41);
    CHECK(opens == 1 && closes == 0 && reads == 0);
    CHECK(colors == 0 && loads == 0 && maps == 0 && !invalid);
    return 0;
}

static int wrong_sizes(void) {
    static const u32 sizes[] = {0, 31, 3487, 3489, 3549, 3551, 65536};
    u8 i;
    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        reset_fake();
        reported_size = sizes[i];
        CHECK(picture_draw(7, 0, 0, 0, 0) == 0xe1);
        CHECK(opens == 1 && closes == 1 && !opened);
        CHECK(reads == 0 && colors == 0 && loads == 0 && maps == 0 && !invalid);
    }
    return 0;
}

static int failed_reads(void) {
    reset_fake();
    fail_read = 1;
    CHECK(picture_draw(7, 0, 0, 0, 0) == 0x52);
    CHECK(closes == 1 && reads == 1 && !opened && !invalid);
    CHECK(colors == 0 && loads == 0 && maps == 0);
    reset_fake();
    fail_read = 5;
    CHECK(picture_draw(7, 0, 0, 0, 0) == 0x52);
    CHECK(closes == 1 && reads == 5 && !opened && !invalid);
    CHECK(colors == 16 && loads == 3 && maps == 0);
    CHECK(!memcmp(loaded, source + 32, 3 * 384));
    return 0;
}

static int short_source(void) {
    reset_fake();
    readable_size = 3487;
    CHECK(picture_draw(7, 0, 0, 0, 0) == 0x53);
    CHECK(closes == 1 && reads == 10 && !opened && !invalid);
    CHECK(loads == 8 && maps == 0);
    CHECK(!memcmp(loaded, source + 32, 8 * 384));
    return 0;
}

static int failed_close(void) {
    reset_fake();
    close_error = 0x63;
    CHECK(picture_draw(7, 0, 0, 0, 0) == 0x63);
    CHECK(closes == 1 && reads == 10 && !opened && !invalid);
    CHECK(loads == 9 && maps == 0);
    reset_fake();
    fail_read = 5;
    close_error = 0x63;
    CHECK(picture_draw(7, 0, 0, 0, 0) == 0x52);
    CHECK(closes == 1 && reads == 5 && !opened && !invalid && maps == 0);
    CHECK(card_io_fault()==0x63);
    CHECK(picture_draw(7,1,0,0,0)==CARD_IO_BLOCKED);
    CHECK(closes==1 && reads==5 && maps==0 && !opened && !invalid);
    return 0;
}


static void two_image(void) {
    static const u8 header[16] = {'T','P','A','2',2,96,72,2,108,0,14,0,0,0,0,0};
    u16 i, value;
    reset_fake();
    memcpy(source, header, 16);
    for (i=0;i<32;++i) {
        value=(u16)(0x100+i*3); source[16+i*2]=(u8)value; source[17+i*2]=(u8)(value>>8);
    }
    memset(source+80,0,14);
    for (i=0;i<108;++i) if(i%3==1) source[80+i/8]|=(u8)(1<<(i%8));
    reported_size=readable_size=3550;
}
static int two_valid(void) {
    u8 slot; u16 i;
    for(slot=0;slot<6;++slot) {
        two_image();
        CHECK(picture_draw(7,0,slot,0,0)==0);
        CHECK(!invalid && opens==1 && closes==1 && reads==11 && colors==32 && loads==9 && maps==108);
        CHECK(read_lengths[0]==16 && read_lengths[1]==78 && position==3550 && palette_batches==1);
        CHECK(!memcmp(loaded,source+94,3456));
        for(i=0;i<32;++i) CHECK(color_indices[i]==64+slot*32+i && color_values[i]==0x100+i*3);
        for(i=0;i<108;++i) CHECK(mapped[i].palette==4+slot*2+(i%3==1));
    }
    return 0;
}
static int malformed(void) {
    u8 i;
    for(i=0;i<16;++i) {
        two_image();source[i]^=1;
        CHECK(picture_draw(7,0,0,0,0)==0xe2);
        CHECK(reads==1 && closes==1 && !opened && !colors && !loads && !maps && !invalid);
    }
    for(i=0;i<3;++i) {
        if(!i) { reset_fake(); source[1]=2; }
        else { two_image();source[i==1?17:49]=2; }
        CHECK(picture_draw(7,0,0,0,0)==0xe2);
        CHECK(closes==1 && !opened && !colors && !loads && !maps && !invalid);
    }
    two_image();source[93]|=0x80;
    CHECK(picture_draw(7,0,0,0,0)==0xe2);
    CHECK(closes==1 && !colors && !loads && !maps && !invalid);
    return 0;
}
static int two_errors(void) {
    u8 i;
    for(i=1;i<=11;++i) {
        two_image();fail_read=i;
        CHECK(picture_draw(7,0,0,0,0)==0x52);
        CHECK(reads==i && closes==1 && !opened && !maps && !invalid);
        if(i<=2) CHECK(!colors && !loads);
        else CHECK(colors==32 && loads == i - 3u);
    }
    two_image();readable_size=3549;
    CHECK(picture_draw(7,0,0,0,0)==0x53 && reads==11 && loads==8 && !maps && closes==1);
    two_image();close_error=0x63;
    CHECK(picture_draw(7,0,0,0,0)==0x63 && reads==11 && loads==9 && !maps && closes==1);
    two_image();fail_read=11;close_error=0x63;
    CHECK(picture_draw(7,0,0,0,0)==0x52 && reads==11 && loads==8 && !maps && closes==1);
    return 0;
}

static int gallery(void) {
    static const u8 header[] = {'T','P','A','3',3,192,144,2,176,1,54,0,0x44,0x33,0x22,0x11};
    reset_fake();
    memset(source, 0, sizeof(source));
    memcpy(source, header, sizeof(header));
    source[80]=1;
    source[133]=0x80;
    expected_path="teo-menu2/gallery/002047-c.bin";
    reported_size=readable_size=sizeof(source);
    CHECK(!picture_gallery(2047,0x11223344UL,0));
    CHECK(loads==36 && maps==432 && reads==37 && closes==1 && !invalid);
    CHECK(load_tiles[0]==512 && load_tiles[35]==932);
    CHECK(mapped[0].x==8 && mapped[0].y==6 && mapped[0].palette==5);
    CHECK(mapped[1].palette==4 && mapped[431].palette==5);
    CHECK(mapped[431].x==31 && mapped[431].y==23 && mapped[431].tile==943);
    reset_fake();
    expected_path="teo-menu2/gallery/002047-s.bin";
    reported_size=readable_size=sizeof(source);
    memcpy(source,header,sizeof(header));
    CHECK(picture_gallery(2047,0x01234567UL,1)==PICTURE_BAD_FORMAT);
    CHECK(closes==1 && !colors && !loads && !maps);
    return 0;
}

int main(int argc, char **argv) {
    int result;
    if (argc != 2) return 2;
    if (!strcmp(argv[1], "valid")) result = valid_images();
    else if (!strcmp(argv[1], "palette_timing")) result = valid_images() || two_valid();
    else if (!strcmp(argv[1], "arguments")) result = invalid_arguments();
    else if (!strcmp(argv[1], "missing")) result = missing_image();
    else if (!strcmp(argv[1], "size")) result = wrong_sizes();
    else if (!strcmp(argv[1], "read")) result = failed_reads();
    else if (!strcmp(argv[1], "short")) result = short_source();
    else if (!strcmp(argv[1], "close")) result = failed_close();
    else if (!strcmp(argv[1], "two")) result = two_valid();
    else if (!strcmp(argv[1], "format")) result = malformed();
    else if (!strcmp(argv[1], "gallery")) result = gallery();
    else if (!strcmp(argv[1], "two_errors")) result = two_errors();
    else return 2;
    if (!result) printf("%s passed\n", argv[1]);
    return result;
}
