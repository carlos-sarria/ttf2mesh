/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2020 by Sergey Fetisov <fsenok@gmail.com>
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

#include "ttf2mesh.h"
#include "ttf_parser.h"
#include "ttf_mesher.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int ttf_load_from_file(const char *filename, ttf_t **output, bool headers_only)
{
    FILE *f;
    int result;
    uint8_t *data;
    int size;
    uint32_t sfntVersion; /* 0x00010000 or 0x4F54544F ('OTTO') */

    data = NULL;
    *output = NULL;

    /* open file and get it size */
    f = fopen(filename, "rb");
    if (f == NULL) return TTF_ERR_OPEN;
    if (fread(&sfntVersion, 1, 4, f) != 4) {
        fclose(f);
        return TTF_ERR_FMT;
    }
    if (big32toh(sfntVersion) != 0x00010000) {
        fclose(f);
        return TTF_ERR_FMT;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return TTF_ERR_FMT;
    }
    size = ftell(f);
    if (size <= 0 || size >= (TTF_MAX_FILE * 1024 * 1024)) {
        fclose(f);
        return TTF_ERR_SIZE;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return TTF_ERR_FMT;
    }

    /* allocate memory to file content */
    data = (uint8_t *)malloc(size);
    if (data == NULL) {
        fclose(f);
        return TTF_ERR_NOMEM;
    }

    /* read file content */
    if (fread(data, 1, size, f) != (size_t)size) {
        free(data);
        fclose(f);
        return TTF_ERR_FMT;
    }

    fclose(f);
    result = ttf_load_from_mem(data, size, output, headers_only);
    free(data);

    if (*output != NULL)
        try_strdup(filename, (char **)&(*output)->filename);

    return result;
}

int ttf_find_glyph(const ttf_t *ttf, uint32_t utf32)
{
    if (ttf->nchars == 0) return -1;
    if (ttf->nchars == 1) return ttf->chars[0] == utf32 ? 0 : -1;

    /* range half division algorithm */
    /* searching with O(log2(N)) */

    int lsi = 0; /* left side index */
    int rsi = ttf->nchars - 1; /* right side index */

    /* trivial cases */
    if (ttf->chars[lsi] == utf32) return ttf->char2glyph[lsi];
    if (ttf->chars[rsi] == utf32) return ttf->char2glyph[rsi];

    /* loop */
    while (rsi - lsi > 1)
    {
        uint32_t mid = (lsi + rsi) / 2u;
        if (ttf->chars[mid] == utf32)
            return ttf->char2glyph[mid];
        if (ttf->chars[mid] > utf32)
            rsi = mid; else
            lsi = mid;
    }
    return -1;
}

int ttf_glyph2mesh(ttf_glyph_t *glyph, ttf_mesh_t **output, uint8_t quality, int features)
{
    ttf_outline_t *o;
    mesher_t *mesh;
    ttf_mesh_t *out;
    int res;

    *output = NULL;
    if (glyph->outline == NULL)
        return TTF_ERR_NO_OUTLINE;

    if (quality < 8) quality = 8;
    if (quality > 128) quality = 128;

    /* Create outline and mesher */
    o = ttf_linear_outline(glyph, quality);
    if (o == NULL) return TTF_ERR_NOMEM;
    if (o->total_points < 3)
    {
        ttf_free_outline(o);
        return TTF_ERR_NO_OUTLINE;
    }
    mesh = create_mesher(o);
    if (mesh == NULL)
    {
        ttf_free_outline(o);
        return TTF_ERR_NOMEM;
    }

    /* Start mesher */
    res = mesher(mesh, 128);
    if (res == MESHER_FAIL) goto failed;
    if (res == MESHER_WARN && (features & TTF_FEATURE_IGN_ERR) == 0) goto failed;

    /* Count number of triangles */
    int nt = 0;
    for (mts_t *t = mesh->tused.next; t != &mesh->tused; t = t->next)
        nt++;

    /* Create output object */
    out = (ttf_mesh_t *)calloc(
        /* this */  sizeof(ttf_mesh_t) +
        /* vert */  mesh->nv * 2 * sizeof(float) +
        /* faces */ nt * 3 * sizeof(int), 1);
    if (out == NULL)
    {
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
    for (int i = 0; i < mesh->nv; i++)
    {
        out->vert[i].x = mesh->v[i].x;
        out->vert[i].y = mesh->v[i].y;
    }
    for (mts_t *t = mesh->tused.next; t != &mesh->tused; t = t->next)
    {
        mvs_t *v1, *v2, *v3;
        float d1[2], d2[2];
        if (IS_CONTOUR_EDGE(t->edge[1]))
            SWAP(mes_t *, t->edge[0], t->edge[1])
        else
        if (IS_CONTOUR_EDGE(t->edge[2]))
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

void ttf_free_mesh(ttf_mesh_t *mesh)
{
    if (mesh == NULL) return;
    free(mesh->outline);
    free(mesh);
}

void ttf_free_mesh3d(ttf_mesh3d_t *mesh)
{
    if (mesh == NULL) return;
    free(mesh->outline);
    free(mesh);
}

void ttf_free_list(ttf_t **list)
{
    if (list == NULL) return;
    for (int i = 0; list[i] != NULL; i++)
        ttf_free(list[i]);
    free(list);
}

void ttf_free(ttf_t *ttf)
{
    int i;
    if (ttf == NULL) return;
    free(ttf->chars);
    if (ttf->glyphs)
        for (i = 0; i < ttf->nglyphs; i++)
            ttf_free_outline(ttf->glyphs[i].outline);
    #define free_string(s) if (s != empty_string) free((char *)s)
    free_string(ttf->filename         );
    free_string(ttf->names.copyright   );
    free_string(ttf->names.family      );
    free_string(ttf->names.subfamily   );
    free_string(ttf->names.unique_id   );
    free_string(ttf->names.full_name   );
    free_string(ttf->names.version     );
    free_string(ttf->names.ps_name     );
    free_string(ttf->names.trademark   );
    free_string(ttf->names.manufacturer);
    free_string(ttf->names.designer    );
    free_string(ttf->names.description );
    free_string(ttf->names.url_vendor  );
    free_string(ttf->names.url_designer);
    free_string(ttf->names.license_desc);
    free_string(ttf->names.locense_url );
    free_string(ttf->names.sample_text );
    free(ttf);
}
