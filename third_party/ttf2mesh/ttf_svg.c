/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2025 - SVG path triangulation extension for ttf2mesh
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "ttf_svg.h"
#include "ttf_mesher.h"
#include "ttf_outline.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

/* Dynamic array for points during parsing */
typedef struct {
    ttf_point_t *points;
    int count;
    int capacity;
} point_array_t;

/* Contour tracking during parsing */
typedef struct {
    int start_index;
    int length;
} contour_info_t;

typedef struct {
    contour_info_t *contours;
    int count;
    int capacity;
} contour_array_t;

/* Parser state */
typedef struct {
    const char *input;
    int pos;
    float current_x;
    float current_y;
    float start_x;      /* Start of current subpath */
    float start_y;
    float last_cp_x;    /* Last control point for smooth bezier */
    float last_cp_y;
    point_array_t points;
    contour_array_t contours;
    float bounds[4];    /* xmin, ymin, xmax, ymax */
} svg_parser_t;

/* Helper functions */
static void init_point_array(point_array_t *arr)
{
    arr->points = NULL;
    arr->count = 0;
    arr->capacity = 0;
}

static void init_contour_array(contour_array_t *arr)
{
    arr->contours = NULL;
    arr->count = 0;
    arr->capacity = 0;
}

static void free_point_array(point_array_t *arr)
{
    if (arr->points) free(arr->points);
    arr->points = NULL;
    arr->count = 0;
    arr->capacity = 0;
}

static void free_contour_array(contour_array_t *arr)
{
    if (arr->contours) free(arr->contours);
    arr->contours = NULL;
    arr->count = 0;
    arr->capacity = 0;
}

static int add_point(point_array_t *arr, float x, float y, bool on_curve)
{
    if (arr->count >= arr->capacity) {
        int new_capacity = arr->capacity == 0 ? 32 : arr->capacity * 2;
        ttf_point_t *new_points = (ttf_point_t *)realloc(arr->points, new_capacity * sizeof(ttf_point_t));
        if (!new_points) return TTF_ERR_NOMEM;
        arr->points = new_points;
        arr->capacity = new_capacity;
    }
    
    arr->points[arr->count].x = x;
    arr->points[arr->count].y = y;
    arr->points[arr->count].onc = on_curve ? 1 : 0;
    arr->points[arr->count].spl = 0;
    arr->points[arr->count].shd = 0;
    arr->points[arr->count].res = 0;
    arr->count++;
    return TTF_DONE;
}

static int add_contour(contour_array_t *arr, int start_index, int length)
{
    if (arr->count >= arr->capacity) {
        int new_capacity = arr->capacity == 0 ? 8 : arr->capacity * 2;
        contour_info_t *new_contours = (contour_info_t *)realloc(arr->contours, new_capacity * sizeof(contour_info_t));
        if (!new_contours) return TTF_ERR_NOMEM;
        arr->contours = new_contours;
        arr->capacity = new_capacity;
    }
    
    arr->contours[arr->count].start_index = start_index;
    arr->contours[arr->count].length = length;
    arr->count++;
    return TTF_DONE;
}

static void update_bounds(svg_parser_t *parser, float x, float y)
{
    if (parser->points.count == 0) {
        parser->bounds[0] = x;  /* xmin */
        parser->bounds[1] = y;  /* ymin */
        parser->bounds[2] = x;  /* xmax */
        parser->bounds[3] = y;  /* ymax */
    } else {
        if (x < parser->bounds[0]) parser->bounds[0] = x;
        if (y < parser->bounds[1]) parser->bounds[1] = y;
        if (x > parser->bounds[2]) parser->bounds[2] = x;
        if (y > parser->bounds[3]) parser->bounds[3] = y;
    }
}

/* Skip whitespace and commas */
static void skip_ws(svg_parser_t *parser)
{
    while (parser->input[parser->pos] &&
           (isspace(parser->input[parser->pos]) || parser->input[parser->pos] == ',')) {
        parser->pos++;
    }
}

/* Parse a floating point number */
static int parse_number(svg_parser_t *parser, float *out)
{
    char *end;
    skip_ws(parser);
    if (!parser->input[parser->pos]) return TTF_ERR_FMT;
    
    *out = strtof(&parser->input[parser->pos], &end);
    if (end == &parser->input[parser->pos]) return TTF_ERR_FMT;
    
    parser->pos = (int)(end - parser->input);
    return TTF_DONE;
}

/* Parse two numbers (coordinate pair) */
static int parse_coord(svg_parser_t *parser, float *x, float *y)
{
    int res;
    if ((res = parse_number(parser, x)) != TTF_DONE) return res;
    skip_ws(parser);
    if ((res = parse_number(parser, y)) != TTF_DONE) return res;
    return TTF_DONE;
}

/* Convert cubic bezier to quadratic bezier approximation */
static void cubic_to_quadratic_bezier(svg_parser_t *parser, 
                                     float x1, float y1,   /* control point 1 */
                                     float x2, float y2,   /* control point 2 */
                                     float x, float y)     /* end point */
{
    /* Simple approximation: use midpoint of control points as quadratic control point */
    float qcp_x = (x1 + x2) / 2.0f;
    float qcp_y = (y1 + y2) / 2.0f;
    
    /* Add control point (off curve) */
    add_point(&parser->points, qcp_x, qcp_y, false);
    update_bounds(parser, qcp_x, qcp_y);
    
    /* Add end point (on curve) */
    add_point(&parser->points, x, y, true);
    update_bounds(parser, x, y);
    
    parser->current_x = x;
    parser->current_y = y;
    parser->last_cp_x = x2;
    parser->last_cp_y = y2;
}

/* SVG path command handlers */
static int handle_moveto(svg_parser_t *parser, bool relative)
{
    float x, y;
    int res;
    
    /* Close previous contour if exists */
    if (parser->points.count > 0) {
        int start = parser->contours.count > 0 ? 
                    parser->contours.contours[parser->contours.count - 1].start_index +
                    parser->contours.contours[parser->contours.count - 1].length : 0;
        int length = parser->points.count - start;
        if (length > 0) {
            if ((res = add_contour(&parser->contours, start, length)) != TTF_DONE)
                return res;
        }
    }
    
    if ((res = parse_coord(parser, &x, &y)) != TTF_DONE) return res;
    
    if (relative) {
        x += parser->current_x;
        y += parser->current_y;
    }
    
    parser->start_x = x;
    parser->start_y = y;
    parser->current_x = x;
    parser->current_y = y;
    
    /* Add starting point */
    if ((res = add_point(&parser->points, x, y, true)) != TTF_DONE) return res;
    update_bounds(parser, x, y);
    
    return TTF_DONE;
}

static int handle_lineto(svg_parser_t *parser, bool relative)
{
    float x, y;
    int res;
    
    if ((res = parse_coord(parser, &x, &y)) != TTF_DONE) return res;
    
    if (relative) {
        x += parser->current_x;
        y += parser->current_y;
    }
    
    if ((res = add_point(&parser->points, x, y, true)) != TTF_DONE) return res;
    update_bounds(parser, x, y);
    
    parser->current_x = x;
    parser->current_y = y;
    
    return TTF_DONE;
}

static int handle_hlineto(svg_parser_t *parser, bool relative)
{
    float x;
    int res;
    
    if ((res = parse_number(parser, &x)) != TTF_DONE) return res;
    
    if (relative) {
        x += parser->current_x;
    }
    
    if ((res = add_point(&parser->points, x, parser->current_y, true)) != TTF_DONE) return res;
    update_bounds(parser, x, parser->current_y);
    
    parser->current_x = x;
    
    return TTF_DONE;
}

static int handle_vlineto(svg_parser_t *parser, bool relative)
{
    float y;
    int res;
    
    if ((res = parse_number(parser, &y)) != TTF_DONE) return res;
    
    if (relative) {
        y += parser->current_y;
    }
    
    if ((res = add_point(&parser->points, parser->current_x, y, true)) != TTF_DONE) return res;
    update_bounds(parser, parser->current_x, y);
    
    parser->current_y = y;
    
    return TTF_DONE;
}

static int handle_curveto(svg_parser_t *parser, bool relative)
{
    float x1, y1, x2, y2, x, y;
    int res;
    
    /* Parse control point 1 */
    if ((res = parse_coord(parser, &x1, &y1)) != TTF_DONE) return res;
    /* Parse control point 2 */
    if ((res = parse_coord(parser, &x2, &y2)) != TTF_DONE) return res;
    /* Parse end point */
    if ((res = parse_coord(parser, &x, &y)) != TTF_DONE) return res;
    
    if (relative) {
        x1 += parser->current_x;
        y1 += parser->current_y;
        x2 += parser->current_x;
        y2 += parser->current_y;
        x += parser->current_x;
        y += parser->current_y;
    }
    
    cubic_to_quadratic_bezier(parser, x1, y1, x2, y2, x, y);
    
    return TTF_DONE;
}

static int handle_smooth_curveto(svg_parser_t *parser, bool relative)
{
    float x1, y1, x2, y2, x, y;
    int res;
    
    /* First control point is reflection of last control point */
    x1 = 2.0f * parser->current_x - parser->last_cp_x;
    y1 = 2.0f * parser->current_y - parser->last_cp_y;
    
    /* Parse second control point */
    if ((res = parse_coord(parser, &x2, &y2)) != TTF_DONE) return res;
    /* Parse end point */
    if ((res = parse_coord(parser, &x, &y)) != TTF_DONE) return res;
    
    if (relative) {
        x2 += parser->current_x;
        y2 += parser->current_y;
        x += parser->current_x;
        y += parser->current_y;
    }
    
    cubic_to_quadratic_bezier(parser, x1, y1, x2, y2, x, y);
    
    return TTF_DONE;
}

static int handle_quadratic_bezier(svg_parser_t *parser, bool relative)
{
    float x1, y1, x, y;
    int res;
    
    /* Parse control point */
    if ((res = parse_coord(parser, &x1, &y1)) != TTF_DONE) return res;
    /* Parse end point */
    if ((res = parse_coord(parser, &x, &y)) != TTF_DONE) return res;
    
    if (relative) {
        x1 += parser->current_x;
        y1 += parser->current_y;
        x += parser->current_x;
        y += parser->current_y;
    }
    
    /* Add control point (off curve) */
    if ((res = add_point(&parser->points, x1, y1, false)) != TTF_DONE) return res;
    update_bounds(parser, x1, y1);
    
    /* Add end point (on curve) */
    if ((res = add_point(&parser->points, x, y, true)) != TTF_DONE) return res;
    update_bounds(parser, x, y);
    
    parser->current_x = x;
    parser->current_y = y;
    parser->last_cp_x = x1;
    parser->last_cp_y = y1;
    
    return TTF_DONE;
}

static int handle_smooth_quadratic_bezier(svg_parser_t *parser, bool relative)
{
    float x1, y1, x, y;
    int res;
    
    /* Control point is reflection of last control point */
    x1 = 2.0f * parser->current_x - parser->last_cp_x;
    y1 = 2.0f * parser->current_y - parser->last_cp_y;
    
    /* Parse end point */
    if ((res = parse_coord(parser, &x, &y)) != TTF_DONE) return res;
    
    if (relative) {
        x += parser->current_x;
        y += parser->current_y;
    }
    
    /* Add control point (off curve) */
    if ((res = add_point(&parser->points, x1, y1, false)) != TTF_DONE) return res;
    update_bounds(parser, x1, y1);
    
    /* Add end point (on curve) */
    if ((res = add_point(&parser->points, x, y, true)) != TTF_DONE) return res;
    update_bounds(parser, x, y);
    
    parser->current_x = x;
    parser->current_y = y;
    parser->last_cp_x = x1;
    parser->last_cp_y = y1;
    
    return TTF_DONE;
}

static int handle_closepath(svg_parser_t *parser)
{
    /* Close path by returning to start point */
    parser->current_x = parser->start_x;
    parser->current_y = parser->start_y;
    
    /* Contour will be finalized in next moveto or at end */
    return TTF_DONE;
}

/* Main parsing function */
int ttf_svg_parse_path(const char *path_data, ttf_svg_path_t **output)
{
    svg_parser_t parser;
    int res;
    char cmd = 0;
    
    *output = NULL;
    
    if (!path_data) return TTF_ERR_FMT;
    
    /* Initialize parser */
    memset(&parser, 0, sizeof(parser));
    parser.input = path_data;
    init_point_array(&parser.points);
    init_contour_array(&parser.contours);
    
    /* Parse path commands */
    while (parser.input[parser.pos]) {
        skip_ws(&parser);
        
        if (!parser.input[parser.pos]) break;
        
        /* Check if this is a new command or repeat of previous */
        if (isalpha(parser.input[parser.pos])) {
            cmd = parser.input[parser.pos];
            parser.pos++;
        }
        
        if (cmd == 0) break;
        
        /* Execute command */
        switch (cmd) {
            case 'M': res = handle_moveto(&parser, false); break;
            case 'm': res = handle_moveto(&parser, true); break;
            case 'L': res = handle_lineto(&parser, false); break;
            case 'l': res = handle_lineto(&parser, true); break;
            case 'H': res = handle_hlineto(&parser, false); break;
            case 'h': res = handle_hlineto(&parser, true); break;
            case 'V': res = handle_vlineto(&parser, false); break;
            case 'v': res = handle_vlineto(&parser, true); break;
            case 'C': res = handle_curveto(&parser, false); break;
            case 'c': res = handle_curveto(&parser, true); break;
            case 'S': res = handle_smooth_curveto(&parser, false); break;
            case 's': res = handle_smooth_curveto(&parser, true); break;
            case 'Q': res = handle_quadratic_bezier(&parser, false); break;
            case 'q': res = handle_quadratic_bezier(&parser, true); break;
            case 'T': res = handle_smooth_quadratic_bezier(&parser, false); break;
            case 't': res = handle_smooth_quadratic_bezier(&parser, true); break;
            case 'Z':
            case 'z': res = handle_closepath(&parser); break;
            default:
                res = TTF_ERR_FMT;
                break;
        }
        
        if (res != TTF_DONE) {
            free_point_array(&parser.points);
            free_contour_array(&parser.contours);
            return res;
        }
        
        /* After M/m command, subsequent coordinate pairs are treated as L/l */
        if (cmd == 'M') cmd = 'L';
        else if (cmd == 'm') cmd = 'l';
    }
    
    /* Finalize last contour */
    if (parser.points.count > 0) {
        int start = parser.contours.count > 0 ? 
                    parser.contours.contours[parser.contours.count - 1].start_index +
                    parser.contours.contours[parser.contours.count - 1].length : 0;
        int length = parser.points.count - start;
        if (length > 0) {
            if ((res = add_contour(&parser.contours, start, length)) != TTF_DONE) {
                free_point_array(&parser.points);
                free_contour_array(&parser.contours);
                return res;
            }
        }
    }
    
    if (parser.contours.count == 0) {
        free_point_array(&parser.points);
        free_contour_array(&parser.contours);
        return TTF_ERR_NO_OUTLINE;
    }
    
    /* Create output structure */
    ttf_svg_path_t *svg_path = (ttf_svg_path_t *)calloc(1, sizeof(ttf_svg_path_t));
    if (!svg_path) {
        free_point_array(&parser.points);
        free_contour_array(&parser.contours);
        return TTF_ERR_NOMEM;
    }
    
    /* Allocate outline structure */
    size_t outline_size = sizeof(ttf_outline_t) + 
                         (parser.contours.count - 1) * sizeof(svg_path->outline->cont[0]);
    svg_path->outline = (ttf_outline_t *)calloc(1, outline_size);
    if (!svg_path->outline) {
        free(svg_path);
        free_point_array(&parser.points);
        free_contour_array(&parser.contours);
        return TTF_ERR_NOMEM;
    }
    
    /* Fill outline structure */
    svg_path->outline->total_points = parser.points.count;
    svg_path->outline->ncontours = parser.contours.count;
    
    for (int i = 0; i < parser.contours.count; i++) {
        contour_info_t *ci = &parser.contours.contours[i];
        svg_path->outline->cont[i].length = ci->length;
        svg_path->outline->cont[i].subglyph_id = -1;
        svg_path->outline->cont[i].subglyph_order = 0;
        
        /* Allocate and copy points for this contour */
        svg_path->outline->cont[i].pt = (ttf_point_t *)malloc(ci->length * sizeof(ttf_point_t));
        if (!svg_path->outline->cont[i].pt) {
            /* Cleanup on error */
            for (int j = 0; j < i; j++) {
                free(svg_path->outline->cont[j].pt);
            }
            free(svg_path->outline);
            free(svg_path);
            free_point_array(&parser.points);
            free_contour_array(&parser.contours);
            return TTF_ERR_NOMEM;
        }
        
        memcpy(svg_path->outline->cont[i].pt, 
               &parser.points.points[ci->start_index],
               ci->length * sizeof(ttf_point_t));
    }
    
    /* Copy bounds */
    memcpy(svg_path->bounds, parser.bounds, sizeof(parser.bounds));
    svg_path->ncontours = parser.contours.count;
    
    /* Cleanup temporary data */
    free_point_array(&parser.points);
    free_contour_array(&parser.contours);
    
    *output = svg_path;
    return TTF_DONE;
}

/* Parse SVG file and extract path data */
int ttf_svg_parse_file(const char *svg_file, ttf_svg_path_t **output)
{
    FILE *f;
    long file_size;
    char *content;
    char *path_start;
    char *d_attr;
    size_t bytes_read;
    int result;
    
    *output = NULL;
    
    /* Open file */
    f = fopen(svg_file, "rb");
    if (!f) return TTF_ERR_OPEN;
    
    /* Get file size */
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return TTF_ERR_FMT;
    }
    file_size = ftell(f);
    if (file_size <= 0 || file_size > 10 * 1024 * 1024) {  /* 10MB limit */
        fclose(f);
        return TTF_ERR_SIZE;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return TTF_ERR_FMT;
    }
    
    /* Read file content */
    content = (char *)malloc(file_size + 1);
    if (!content) {
        fclose(f);
        return TTF_ERR_NOMEM;
    }
    
    bytes_read = fread(content, 1, file_size, f);
    fclose(f);
    
    if (bytes_read != (size_t)file_size) {
        free(content);
        return TTF_ERR_FMT;
    }
    content[file_size] = '\0';
    
    /* Find <path element */
    path_start = strstr(content, "<path");
    if (!path_start) {
        free(content);
        return TTF_ERR_NO_OUTLINE;
    }
    
    /* Find d=" attribute */
    d_attr = strstr(path_start, "d=\"");
    if (!d_attr) {
        free(content);
        return TTF_ERR_NO_OUTLINE;
    }
    d_attr += 3;  /* Skip d=" */
    
    /* Find closing quote */
    char *d_end = strchr(d_attr, '"');
    if (!d_end) {
        free(content);
        return TTF_ERR_FMT;
    }
    *d_end = '\0';
    
    /* Parse the path data */
    result = ttf_svg_parse_path(d_attr, output);
    
    free(content);
    return result;
}

/* Triangulate SVG path to 2D mesh */
int ttf_svg2mesh(ttf_svg_path_t *svg_path, ttf_mesh_t **output, uint8_t quality, int features)
{
    ttf_outline_t *o;
    mesher_t *mesh;
    ttf_mesh_t *out;
    int res;
    
    *output = NULL;
    
    if (!svg_path || !svg_path->outline) return TTF_ERR_NO_OUTLINE;
    
    if (quality < 8) quality = 8;
    if (quality > 128) quality = 128;
    
    /* We need to create a temporary glyph structure to use ttf_linear_outline */
    /* For SVG paths, we directly access the outline linearization */
    /* Since we already have an outline, we can use the mesher directly after basic linearization */
    
    /* Allocate linearized outline */
    int total_linear_points = 0;
    for (int i = 0; i < svg_path->outline->ncontours; i++) {
        total_linear_points += linearize_contour(
            svg_path->outline->cont[i].pt, NULL, 
            svg_path->outline->cont[i].length, quality);
    }
    
    o = allocate_ttf_outline(svg_path->outline->ncontours, total_linear_points);
    if (!o) return TTF_ERR_NOMEM;
    
    o->ncontours = svg_path->outline->ncontours;
    o->total_points = 0;
    
    for (int i = 0; i < svg_path->outline->ncontours; i++) {
        int npts = linearize_contour(
            svg_path->outline->cont[i].pt, NULL,
            svg_path->outline->cont[i].length, quality);
        
        o->cont[i].pt = (ttf_point_t *)malloc(npts * sizeof(ttf_point_t));
        if (!o->cont[i].pt) {
            /* Cleanup on error */
            for (int j = 0; j < i; j++) {
                free(o->cont[j].pt);
            }
            free(o);
            return TTF_ERR_NOMEM;
        }
        
        linearize_contour(
            svg_path->outline->cont[i].pt, o->cont[i].pt,
            svg_path->outline->cont[i].length, quality);
        
        npts = ttf_fix_linear_bags(o->cont[i].pt, npts);
        fill_shading_flags(o->cont[i].pt, npts);
        
        o->cont[i].length = npts;
        o->cont[i].subglyph_id = svg_path->outline->cont[i].subglyph_id;
        o->cont[i].subglyph_order = svg_path->outline->cont[i].subglyph_order;
        o->total_points += npts;
    }
    
    if (o->total_points < 3) {
        ttf_free_outline(o);
        return TTF_ERR_NO_OUTLINE;
    }
    
    /* Create mesher */
    mesh = create_mesher(o);
    if (!mesh) {
        ttf_free_outline(o);
        return TTF_ERR_NOMEM;
    }
    
    /* Run mesher */
    res = mesher(mesh, 128);
    if (res == MESHER_FAIL) goto failed;
    if (res == MESHER_WARN && (features & TTF_FEATURE_IGN_ERR) == 0) goto failed;
    
    /* Count triangles */
    int nt = 0;
    for (mts_t *t = mesh->tused.next; t != &mesh->tused; t = t->next)
        nt++;
    
    /* Create output object */
    out = (ttf_mesh_t *)calloc(
        sizeof(ttf_mesh_t) +
        mesh->nv * 2 * sizeof(float) +
        nt * 3 * sizeof(int), 1);
    if (!out) {
        ttf_free_outline(o);
        free_mesher(mesh);
        return TTF_ERR_NOMEM;
    }
    
    out->nvert = mesh->nv;
    out->nfaces = 0;
    out->outline = o;
    *(void **)&out->vert = out + 1;
    *(void **)&out->faces = &out->vert[out->nvert];
    
    /* Fill output object */
    for (int i = 0; i < mesh->nv; i++) {
        out->vert[i].x = mesh->v[i].x;
        out->vert[i].y = mesh->v[i].y;
    }
    
    for (mts_t *t = mesh->tused.next; t != &mesh->tused; t = t->next) {
        mvs_t *v1, *v2, *v3;
        float d1[2], d2[2];
        
        if (IS_CONTOUR_EDGE(t->edge[1]))
            SWAP(mes_t *, t->edge[0], t->edge[1])
        else if (IS_CONTOUR_EDGE(t->edge[2]))
            SWAP(mes_t *, t->edge[0], t->edge[2])
        
        v1 = EDGES_COMMON_VERT(t->edge[0], t->edge[1]);
        v2 = EDGES_COMMON_VERT(t->edge[0], t->edge[2]);
        v3 = EDGES_COMMON_VERT(t->edge[1], t->edge[2]);
        VECSUB(d1, &v1->x, &v2->x);
        VECSUB(d2, &v1->x, &v3->x);
        if (VECCROSS(d1, d2) < 0)
            SWAP(mvs_t *, v1, v2);
        
        out->faces[out->nfaces].v1 = v1 - mesh->v;
        out->faces[out->nfaces].v2 = v2 - mesh->v;
        out->faces[out->nfaces].v3 = v3 - mesh->v;
        out->nfaces++;
    }
    
    *output = out;
    free_mesher(mesh);
    return TTF_DONE;
    
failed:
    ttf_free_outline(o);
    free_mesher(mesh);
    return TTF_ERR_MESHER;
}

/* Triangulate SVG path to 3D mesh */
int ttf_svg2mesh3d(ttf_svg_path_t *svg_path, ttf_mesh3d_t **output, uint8_t quality, int features, float depth)
{
    ttf_mesh_t *mesh2d;
    ttf_mesh3d_t *out;
    int res;
    
    *output = NULL;
    
    /* First create 2D mesh */
    res = ttf_svg2mesh(svg_path, &mesh2d, quality, features);
    if (res != TTF_DONE) return res;
    
    /* Convert to 3D with depth extrusion */
    /* Calculate size needed for vertices, faces, and normals */
    /* Use explicit sizes instead of sizeof on undefined pointer */
    size_t vert_size = mesh2d->nvert * 2 * (3 * sizeof(float));  /* x, y, z per vertex */
    size_t face_size = mesh2d->nfaces * 2 * (3 * sizeof(int));   /* 3 vertex indices per face */
    size_t normal_size = mesh2d->nfaces * 2 * 3 * (3 * sizeof(float));  /* 3 normals per face, xyz per normal */
    
    out = (ttf_mesh3d_t *)calloc(
        sizeof(ttf_mesh3d_t) + vert_size + face_size + normal_size, 1);
    
    if (!out) {
        ttf_free_mesh(mesh2d);
        return TTF_ERR_NOMEM;
    }
    
    out->nvert = mesh2d->nvert * 2;
    out->nfaces = mesh2d->nfaces * 2;
    out->outline = mesh2d->outline;
    mesh2d->outline = NULL;  /* Transfer ownership */
    
    /* Set up pointers to data following the struct */
    uint8_t *ptr = (uint8_t *)(out + 1);
    out->vert = (void *)ptr;
    ptr += vert_size;
    out->faces = (void *)ptr;
    ptr += face_size;
    out->normals = (void *)ptr;
    
    /* Create front and back vertices */
    for (int i = 0; i < mesh2d->nvert; i++) {
        out->vert[i].x = mesh2d->vert[i].x;
        out->vert[i].y = mesh2d->vert[i].y;
        out->vert[i].z = 0.0f;
        
        out->vert[i + mesh2d->nvert].x = mesh2d->vert[i].x;
        out->vert[i + mesh2d->nvert].y = mesh2d->vert[i].y;
        out->vert[i + mesh2d->nvert].z = depth;
    }
    
    /* Create front and back faces */
    for (int i = 0; i < mesh2d->nfaces; i++) {
        /* Front face */
        out->faces[i].v1 = mesh2d->faces[i].v1;
        out->faces[i].v2 = mesh2d->faces[i].v2;
        out->faces[i].v3 = mesh2d->faces[i].v3;
        
        /* Back face (reversed winding) */
        out->faces[i + mesh2d->nfaces].v1 = mesh2d->faces[i].v1 + mesh2d->nvert;
        out->faces[i + mesh2d->nfaces].v2 = mesh2d->faces[i].v3 + mesh2d->nvert;
        out->faces[i + mesh2d->nfaces].v3 = mesh2d->faces[i].v2 + mesh2d->nvert;
        
        /* Normals (simplified) */
        out->normals[i * 3 + 0].x = 0.0f;
        out->normals[i * 3 + 0].y = 0.0f;
        out->normals[i * 3 + 0].z = 1.0f;
        out->normals[i * 3 + 1] = out->normals[i * 3 + 0];
        out->normals[i * 3 + 2] = out->normals[i * 3 + 0];
        
        int j = i + mesh2d->nfaces;
        out->normals[j * 3 + 0].x = 0.0f;
        out->normals[j * 3 + 0].y = 0.0f;
        out->normals[j * 3 + 0].z = -1.0f;
        out->normals[j * 3 + 1] = out->normals[j * 3 + 0];
        out->normals[j * 3 + 2] = out->normals[j * 3 + 0];
    }
    
    *output = out;
    ttf_free_mesh(mesh2d);
    return TTF_DONE;
}

/* Free SVG path object */
void ttf_free_svg_path(ttf_svg_path_t *svg_path)
{
    if (!svg_path) return;
    
    if (svg_path->outline) {
        for (int i = 0; i < svg_path->outline->ncontours; i++) {
            free(svg_path->outline->cont[i].pt);
        }
        free(svg_path->outline);
    }
    
    free(svg_path);
}
