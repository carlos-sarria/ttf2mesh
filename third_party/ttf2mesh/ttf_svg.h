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

#ifndef TTF_SVG_H
#define TTF_SVG_H

#include "ttf2mesh.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ttf_svg_path_t is defined in ttf2mesh.h */

/**
 * @brief Parse SVG path data string
 * @param path_data SVG path data string (e.g., "M 0,0 L 100,100 Z")
 * @param output Pointer to svg path object or NULL if error occurred
 * @return Operation result TTF_XXX
 * 
 * This function parses SVG path commands (M, L, H, V, C, S, Q, T, A, Z)
 * and converts them to a ttf_outline_t structure that can be triangulated.
 * 
 * Supported commands:
 * - M/m: moveto (absolute/relative)
 * - L/l: lineto (absolute/relative)
 * - H/h: horizontal lineto (absolute/relative)
 * - V/v: vertical lineto (absolute/relative)
 * - C/c: cubic bezier (absolute/relative)
 * - S/s: smooth cubic bezier (absolute/relative)
 * - Q/q: quadratic bezier (absolute/relative)
 * - T/t: smooth quadratic bezier (absolute/relative)
 * - Z/z: closepath
 */
int ttf_svg_parse_path(const char *path_data, ttf_svg_path_t **output);

/**
 * @brief Parse SVG file and extract all path elements
 * @param svg_file Path to SVG file
 * @param output Pointer to svg path object or NULL if error occurred
 * @return Operation result TTF_XXX
 * 
 * This function reads an SVG file, extracts all <path> elements,
 * combines them into a single outline, and converts to ttf_outline_t.
 */
int ttf_svg_parse_file(const char *svg_file, ttf_svg_path_t **output);

/**
 * @brief Convert SVG path to 2D mesh
 * @param svg_path Pointer to svg path object
 * @param output Pointer to mesh object or NULL if error occurred
 * @param quality Number of points to circle (see TTF_QUALITY_XXX)
 * @param features Process features and tricks (see TTF_FEATURES_DFLT, TTF_FEATURE_XXX)
 * @return Operation result TTF_XXX
 * 
 * This function triangulates the SVG path outline using the same
 * meshing algorithm as ttf_glyph2mesh.
 */
int ttf_svg2mesh(ttf_svg_path_t *svg_path, ttf_mesh_t **output, uint8_t quality, int features);

/**
 * @brief Convert SVG path to 3D mesh
 * @param svg_path Pointer to svg path object
 * @param output Pointer to mesh3d object or NULL if error occurred
 * @param quality Number of points to circle (see TTF_QUALITY_XXX)
 * @param features Process features and tricks (see TTF_FEATURES_DFLT, TTF_FEATURE_XXX)
 * @param depth Depth of the object
 * @return Operation result TTF_XXX
 * 
 * This function triangulates the SVG path outline into a 3D mesh
 * with the specified depth extrusion.
 */
int ttf_svg2mesh3d(ttf_svg_path_t *svg_path, ttf_mesh3d_t **output, uint8_t quality, int features, float depth);

/**
 * @brief Free the svg path object
 * @param svg_path Pointer to svg path object
 * 
 * It is necessary to call after working with svg path object
 * which was allocated by ttf_svg_parse_path or ttf_svg_parse_file
 */
void ttf_free_svg_path(ttf_svg_path_t *svg_path);

#ifdef __cplusplus
}
#endif

#endif /* TTF_SVG_H */
