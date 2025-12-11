#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <getopt.h>
#include <string.h>

#define PAD(W) (4 - (W * sizeof(RGB)) % 4) % 4  // Padding в байтах в конце строки
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

#pragma pack(push, 1)
typedef struct
{
    unsigned short signature;   // 2
    unsigned int filesize;      // 4
    unsigned short reserved1;   // 2
    unsigned short reserved2;   // 2
    unsigned int pixelArrOffset;// 4 Смещение в байтах от начала файла до начала массива пикселей
} BitmapFileHeader;

typedef struct
{
    unsigned int headerSize;         // Размер этой структуры (обычно 40)
    unsigned int width;              // Ширина изображения в пикселях
    unsigned int height;             // Высота изображения в пикселях
    unsigned short planes;           // Чилсо цветовых плоскостей (всегда 1)
    unsigned short bitsPerPixel;     // Глубина цвета (24 = RGB, 32 = RGBA и т.д.)
    unsigned int compression;        // Тип сжатия (обычно 0 - без сжатия)
    unsigned int imageSize;          // Размер массива пикселей (может быть 0 при compression = 0)
    unsigned int xPixelsPerMeter;    // Горизонтальное разрешение
    unsigned int yPixelsPerMeter;    // Вертикальное разрешение
    unsigned int colorsInColorTable; // Количество цветов в палитре. Только для 1, 4, 8 бит
    unsigned int importantColorCount;// Сколько цветов реально используется (0 = все)
} BitmapInfoHeader;

typedef struct  // Структура описывает один пиксель изображения в формате 24-битного BMP
{
    unsigned char b;
    unsigned char g;
    unsigned char r;
} RGB;

typedef struct BMP {
    BitmapFileHeader bmfh;  // Заголовок файла BMP (14 байт)
    BitmapInfoHeader bmih;  // Заглоловк изображения (DIB, обычно 40 байт)
    RGB** data;             // Двумерный массив пикселей (строки x столбцы)
} BMP;
#pragma pack(pop)

// Функции для работы с BMP
bool openBMP(const char* path, BMP* img);
void saveBMP(const char* path, BMP img);
void freeBMP(BMP* img);
void printInfo(const BMP* img);

// Парсинг
bool parseColor(const char* s, RGB* color);
bool parsePoints(const char* s, int pts[6], int max_w, int max_h);

// Обработка
void drawLine(BMP* img, int x0, int y0, int x1, int y1, int thickness, RGB color);
void drawTriangle(BMP* img, int pts[6], int thickness, RGB color, bool flag_fill, RGB fill_color);
void scanlineFill(BMP* img, int pts[6], RGB fill_color);

void findAndRecolorBiggestRect(BMP* img, RGB old_color, RGB new_color);
BMP createCollage(const BMP* src, int num_x, int num_y);

// Справка
void print_usage(const char* progname);

int main(int argc, char* argv[]) {
    BMP img = {0};
    if(argc == 1) {            // Вызов справки при отсутствии аргументов
        print_usage(argv[0]);
        return 0;
    }

    // Опции
    bool flag_info = false, flag_triangle = false, flag_fill = false, flag_bigrect = false, flag_collage = false;
    char *opt_points = NULL, *opt_color = NULL, *opt_fill_color = NULL;
    int opt_thickness = 1;
    char *opt_old_color = NULL, *opt_new_color = NULL;
    int opt_nx = 1, opt_ny = 1;
    char* output_file = NULL;
    char* input_file = NULL;

    static struct option long_options[] =
    {
        {"help", no_argument, 0, 'h'},
        {"info", no_argument, 0, 'i'},
        {"triangle", no_argument, 0, 't'},
        {"points", required_argument, 0, 'p'},
        {"thickness", required_argument, 0, 'k'},
        {"color", required_argument, 0, 'c'},
        {"fill", no_argument, 0, 'f'},
        {"fill_color", required_argument, 0, 'l'},
        {"biggest_rect", no_argument, 0, 'b'},
        {"old_color", required_argument, 0, 'o'},
        {"new_color", required_argument, 0, 'n'},
        {"collage", no_argument, 0, 'g'},
        {"number_x", required_argument, 0, 'x'},
        {"number_y", required_argument, 0, 'y'},
        {"output", required_argument, 0, 'O'},
        {"input", required_argument, 0, 'I'},
        {0, 0, 0, 0}
    };

    int c, option_index = 0;
    while((c = getopt_long(argc, argv, "hitp:k:c:fbo:n:gx:y:O:", long_options, &option_index)) != -1) {
        switch(c) {
            case 'h':
                print_usage(argv[0]);
                exit(0);
            case 'i': flag_info = true; break;
            case 't': flag_triangle = true; break;
            case 'p': opt_points = optarg; break;
            case 'k': opt_thickness = atoi(optarg); break;
            case 'c': opt_color = optarg; break;
            case 'f': flag_fill = true; break;
            case 'l': opt_fill_color = optarg; break;
            case 'b': flag_bigrect = true; break;
            case 'o': opt_old_color = optarg; break;
            case 'n': opt_new_color = optarg; break;
            case 'g': flag_collage = true; break;
            case 'x': opt_nx = atoi(optarg); break;
            case 'y': opt_ny = atoi(optarg); break;
            case 'O': output_file = optarg; break;
            case 'I': input_file = optarg; break;
            default:
                fprintf(stderr, "Unknown option\n"); exit(1);
        }
    }

    if(!input_file) {
        if(optind<argc) input_file = argv[optind];
        else { return 40;}
    }
    if(!output_file) output_file = "out.bmp";

    // Проверка одиночности опреции
    int ops = flag_info + flag_triangle + flag_collage + flag_bigrect;
    if(ops != 1) { fprintf(stderr, "Specify exactly one operation\n"); exit(1);}

    if(!openBMP(input_file, &img)) {
        printf("Failed to open BMP file\n");
        return 44;
    }
    
    if(flag_info) {
        printInfo(&img);
    } else if(flag_triangle) {
        RGB fcol;
        if(opt_thickness <= 0) {
            freeBMP(&img);
            return 40;
        }
        int pts[6];
        if(!opt_points || !parsePoints(opt_points, pts, img.bmih.width, img.bmih.height)) {\
            freeBMP(&img);
            return 40;
        }
        RGB col;
        if(!parseColor(opt_color, &col)) {
            freeBMP(&img);
            return 40;
        }
        for(int i=1; i<6; i+=2) {
            pts[i] = img.bmih.height - 1 - pts[i];
            if(pts[i] < 0 || pts[i] >= img.bmih.height) {
                freeBMP(&img);
                return 40;
            }
        }
        if(flag_fill) {
            if(opt_fill_color) {
                if(!parseColor(opt_fill_color, &fcol)) {
                    freeBMP(&img);
                    return 40;
                }
            } else {
                fcol = col; // Используем цвет линии, если fill_color не указан
            }
        }
        drawTriangle(&img, pts, opt_thickness, col, flag_fill, fcol);
        saveBMP(output_file, img);
    } else if(flag_bigrect) {
        if(!opt_old_color || !opt_new_color) {
            freeBMP(&img);
            return 40;
        }
        RGB oldc, newc;
        if(!parseColor(opt_old_color, &oldc) || !parseColor(opt_new_color, &newc)) {
            freeBMP(&img);
            return 40;
        }
        findAndRecolorBiggestRect(&img, oldc, newc);
        saveBMP(output_file, img);
    } else if(flag_collage) {
        if(opt_nx <= 0 || opt_ny <= 0) {
            freeBMP(&img);
            return 40;
        }
        BMP coll = createCollage(&img, opt_nx, opt_ny);
        if(!coll.data) {
            freeBMP(&img);
            return 40;
        }
        saveBMP(output_file, coll);
        freeBMP(&coll);
    }

    freeBMP(&img);
    return 0;
}

void print_usage(const char* progname) {
    printf("Course work for option 4.7, created by Egor Svintsov.\n");
    printf("Usage: %s [OPTIONS] input.bmp\n", progname);
    puts("");
    puts("Operations (choose exactly one):");
    puts("  -i, --info          Print detailed information about the BMP file.");
    puts("  -t, --triangle      Draw a triangle.");
    puts("                  -p, --points x1.y1.x2.y2.x3.y3  Coordinates of the three vertieces");
    puts("                  -k, --thickness N               Line thickness (integer >0)");
    puts("                  -c, --color rrr.ggg.bbb         Line color (e.g. 255.0.0)");
    puts("                  -f, --fill                      Fill the triangle");
    puts("                  --fill_color rrr.ggg.bbb    Fill color (if --fill)");
    puts("  -b, --biggest_rect  Find the largest rectangle of a given color and repaint it.");
    puts("                  -o, --old_color rrr.ggg.bbb     Color to search for");
    puts("                  -n, --new_color rrr.ggg.bbb     Color to repaint");
    puts("  -g, --collage       Create an NxM collage from the same image.");
    puts("                  -x, --number_x N                Number of tiles along X (>0)");
    puts("                  -y, --number_y M                Number of tiles along Y (>0)");
    puts("");
    puts("General options:");
    puts("  -h, --help      Show help message and exit");
    puts("  -O, --output F  Write output to file F (default: out.bmp)");
    puts("");
    puts("Examples:");
    printf("  %s --info input.bmp\n", progname);
    printf("  %s --triangle --points 10.10.100.10.50.80 --thickness 3 \\\n"
           "     --color 0.0.255 --fill --fill_color 255.255.0 input.bmp\n",
           progname);
    printf("  %s --biggest_rect --old_color 255.0.0 --new_color 0.255.0 input.bmp\n",
        progname);
    printf("  %s --collage --number_x 3 --number_y 2 input.bmp -o collage.bmp\n",
        progname);
}

bool openBMP(const char* path, BMP* img) {
    FILE* f = fopen(path, "rb");
    if(!f) return false;
    
    if(fread(&img->bmfh, sizeof(BitmapFileHeader), 1, f) != 1) {
        fclose(f);
        return false;
    }

    if(img->bmfh.signature != 0x4D42) {
        fclose(f);
        return false;
    }

    if(fread(&img->bmih, sizeof(BitmapInfoHeader), 1, f) != 1) {
        fclose(f);
        return false;
    }

    if(img->bmih.bitsPerPixel != 24 || img->bmih.compression != 0) {
        fclose(f);
        return false;
    }

    size_t w = img->bmih.width;
    size_t h = img->bmih.height;

    img->data = (RGB**)malloc(h * sizeof(RGB*));
    for(size_t i=0; i<h; i++) {
        img->data[i] = (RGB*)calloc(w * sizeof(RGB) + PAD(w), sizeof(char));
        fread(img->data[i], sizeof(RGB), w, f);
        fseek(f, PAD(w), SEEK_CUR); 
    }

    fclose(f);
    return true;
}

void saveBMP(const char* path, BMP img) {
    FILE* f = fopen(path, "wb");
    
    fwrite(&img.bmfh, sizeof(BitmapFileHeader), 1, f);
    fwrite(&img.bmih, sizeof(BitmapInfoHeader), 1, f);

    size_t w = img.bmih.width;
    size_t h = img.bmih.height;

    for(size_t i=0; i<h; i++) {
        fwrite(img.data[i], sizeof(RGB), w, f);
        char pad[3] = {0, 0, 0};
        fwrite(pad, sizeof(char), PAD(w), f);
    }

    fclose(f);
}

void freeBMP(BMP* img) {
    for(int i=0; i<img->bmih.height; i++) {
        free(img->data[i]);
    }
    free(img->data);
}

void printInfo(const BMP* img) {
    printf("Width: %u\nHeight: %u\nBitsPerPixel: %u\nCompression: %u\nImage size: %u bytes\n"
        "X pixels per meter: %u\nY pixels per meter: %u\nColors in color table: %u\nImportant colors count: %u\n",
    img->bmih.width, img->bmih.height, img->bmih.bitsPerPixel, img->bmih.compression, img->bmih.imageSize, 
    img->bmih.xPixelsPerMeter, img->bmih.yPixelsPerMeter, img->bmih.colorsInColorTable, img->bmih.importantColorCount);
}

bool parseColor(const char* s, RGB* color) {
    int r, g, b;
    if(sscanf(s, "%d.%d.%d", &r, &g, &b) != 3) return false;
    if(r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) return false;
    color->r = (unsigned char)r;
    color->g = (unsigned char)g;
    color->b = (unsigned char)b;
    return true;
}

bool parsePoints(const char* s, int pts[6], int max_w, int max_h) {
    if(sscanf(s, "%d.%d.%d.%d.%d.%d", &pts[0],&pts[1],&pts[2],&pts[3],&pts[4],&pts[5]) != 6) 
        return false;
    
    for(int i=0; i<6; i+=2) {
        if(pts[i] < 0 || pts[i] >= max_w || pts[i+1] < 0 || pts[i+1] >= max_h)
            return false;
    }
    return true;
}

void drawLine(BMP* img, int x0, int y0, int x1, int y1, int thickness, RGB color) {
    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    while(true) {
        // Рисуем точку с толщиной
        for(int tx=-thickness/2; tx<=thickness/2; tx++) {
            for(int ty=-thickness/2; ty<=thickness/2; ty++) {
                int px = x0 + tx;
                int py = y0 + ty;
                if(px >= 0 && py >= 0 && px < img->bmih.width && py < img->bmih.height) {
                    img->data[py][px] = color;
                }
            }
        }

        // Если дошли до конца - выходим
        if(x0 == x1 && y0 == y1) {
            break;
        }

        // Коррекция направления по ошибке
        int e2 = 2 * err;
        if(e2 > -dy) {err -= dy; x0 += sx;}
        if(e2 < dx) {err += dx; y0 += sy;}
    }
}

void scanlineFill(BMP* img, int pts[6], RGB fill_color) {
    // Найти Y-min, Y-max
    int ymin = pts[1], ymax = pts[1];
    for(int i=1; i<6; i+=2){ ymin = MIN(ymin, pts[i]); ymax = MAX(ymax, pts[i]);}
    for(int y=ymin; y<=ymax; y++) {
        int intersections[3] = {0}, cnt=0;
        for(int e=0; e<3; e++) {
            int x1 = pts[2*e], y1 = pts[2*e+1], x2 = pts[2*((e+1)%3)], y2 = pts[2*((e+1)%3)+1];
            if((y1 < y && y2 >= y) || (y2 < y && y1 >= y)) {
                intersections[cnt++] = x1 + (y-y1)*(x2-x1)/(y2-y1);
            }
        }
        if(cnt == 2) {
            int xstart = MIN(intersections[0], intersections[1]);
            int xend = MAX(intersections[0], intersections[1]);
            for(int x=xstart; x<=xend; x++) {
                if(x >= 0 && x < img->bmih.width && y >= 0 && y < img->bmih.height) {
                    img->data[y][x] = fill_color;
                }
            }
        }
    }
}

void drawTriangle(BMP* img, int pts[6], int thickness, RGB color, bool flag_fill, RGB fill_color) {
    if(flag_fill) scanlineFill(img, pts, fill_color);
    drawLine(img, pts[0], pts[1], pts[2], pts[3], thickness, color);
    drawLine(img, pts[2], pts[3], pts[4], pts[5], thickness, color);
    drawLine(img, pts[4], pts[5], pts[0], pts[1], thickness, color);
}

void findAndRecolorBiggestRect(BMP* img, RGB old_color, RGB new_color) {
    int w = img->bmih.width, h = img->bmih.height;
    int maxrectwidth = 0, maxrectheight = 0;
    int maxrectx = 0, maxrecty = 0;

    for(int i=0; i<h; i++) {
        for(int j=0; j<w; j++) {
            if(memcmp(&img->data[i][j], &old_color, sizeof(RGB)) != 0) continue;
            int rectwidth = 1;
            while(j+rectwidth < w &&
                memcmp(&img->data[i][j+rectwidth], &old_color, sizeof(RGB))==0) {
                    rectwidth++;
                }
            
            int rectheight = 1;
            for(;;) {
                int next_row = i + rectheight;
                if(next_row >= h) break;

                int validRow = 1;
                for(int k=0; k<rectwidth; k++) {
                    if(memcmp(&img->data[next_row][j+k], &old_color, sizeof(RGB)) != 0) {
                        validRow = 0;
                        break;
                    }
                }
                if(!validRow) break;
                rectheight++;
            }

            if(rectheight * rectwidth > maxrectheight * maxrectwidth) {
                maxrectheight = rectheight;
                maxrectwidth = rectwidth;
                maxrectx = j;
                maxrecty = i;
            }
        }
    }

    for(int y=maxrecty; y<maxrecty+maxrectheight; y++) {
        for(int x=maxrectx; x<maxrectx+maxrectwidth; x++) {
            img->data[y][x] = new_color;
        }
    }
}

BMP createCollage(const BMP* src, int num_x, int num_y) {
    BMP out = {0};
    int w = src->bmih.width, h = src->bmih.height;
    int new_w = w * num_x;
    int new_h = h * num_y;

    out.bmfh = src->bmfh;
    out.bmih = src->bmih;
    out.bmih.width = new_w;
    out.bmih.height = new_h;

    int padding = PAD(new_w);
    out.bmfh.pixelArrOffset = sizeof(BitmapFileHeader) + sizeof(BitmapInfoHeader);
    out.bmfh.filesize = out.bmfh.pixelArrOffset + new_h * (new_w * sizeof(RGB) + padding);

    out.data = malloc(sizeof(RGB*) * new_h);
    if(!out.data) return out;
    for(int y=0; y<new_h; y++) {
        out.data[y] = malloc(sizeof(RGB) * new_w);
        if(!out.data[y]) {
            for(int i=0; i<y; i++) free(out.data[i]);
            free(out.data);
            return (BMP){0};
        }
        int sy = y % h;
        for(int x=0; x<new_w; x++) {
            int sx = x % w;
            out.data[y][x] = src->data[sy][sx];
        }
    }

    return out;
    
}

BMP generateBlankBMP(size_t w, size_t h) {
    BMP img;

    img.bmfh.signature = 0x4D42;
    img.bmfh.filesize = sizeof(BitmapFileHeader) + sizeof(BitmapInfoHeader) + w * h * sizeof(RGB) + (h * PAD(w));
    img.bmfh.reserved1 = 0;
    img.bmfh.reserved2 = 0;
    img.bmfh.pixelArrOffset = sizeof(BitmapFileHeader) + sizeof(BitmapInfoHeader);

    img.bmih.headerSize = sizeof(BitmapInfoHeader);
    img.bmih.width = w;
    img.bmih.height = h;
    img.bmih.planes = 1;
    img.bmih.bitsPerPixel = 8 * sizeof(RGB);
    img.bmih.compression = 0;
    img.bmih.imageSize = w * h * sizeof(RGB);
    img.bmih.xPixelsPerMeter = 4700;
    img.bmih.yPixelsPerMeter = 4700;
    img.bmih.colorsInColorTable = 0;
    img.bmih.importantColorCount = 0;

    img.data = (RGB**)malloc(h * sizeof(RGB*));
    for(size_t i=0; i<h; i++) {
        img.data[i] = (RGB*)calloc(w * sizeof(RGB) + PAD(w), sizeof(char));
        for(size_t j=0; j<w; j++) {
            img.data[i][j].r = 255;
            img.data[i][j].g = 0;
            img.data[i][j].b = 255;
        }
    }

    return img;
}