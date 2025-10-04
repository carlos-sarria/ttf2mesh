/****************************************************************************
 @file test_ttf2mesh.c
 @author Assistant
 @date 2025-01-19
 @brief Standalone test suite for ttf2mesh library functionality
 
 This test file directly tests the ttf2mesh library by loading all TTF fonts
 from the assets folder, triangulating glyphs, and printing detailed results.
 Does NOT use the vxGraphics engine.
 ****************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "ttf2mesh.h"

// Font file paths in assets directory
static const char* font_files[] = {
    "assets/Roboto-Regular.ttf"
};

static const char* font_names[] = {
    "Roboto Regular"
};

static const int num_fonts = sizeof(font_files) / sizeof(font_files[0]);

// Test character ranges for different font types
// For regular text fonts, test common ASCII characters
static const uint32_t text_test_chars[] = {
    'A', 'B', 'C', 'a', 'b', 'c', '0', '1', '2', '!', '?', '.', ' ',
    0x00C0, 0x00E9, 0x00F1, // À, é, ñ (accented characters)
    0x03B1, 0x03B2, 0x03B3, // α, β, γ (Greek letters)
    0
};

// For icon fonts, test specific icon codepoints (these are typical ranges)
static const uint32_t icon_test_chars[] = {
    0xE000, 0xE001, 0xE002, 0xE003, 0xE004, // Private Use Area (typical for icon fonts)
    0xE010, 0xE020, 0xE030, 0xE040, 0xE050,
    0xF000, 0xF001, 0xF002, 0xF003, 0xF004, // Alternative Private Use Area
    0
};

// Error code to string conversion
const char* ttf_error_to_string(int error) {
    switch(error) {
        case TTF_DONE: return "TTF_DONE";
        case TTF_ERR_NOMEM: return "TTF_ERR_NOMEM (Out of memory)";
        case TTF_ERR_SIZE: return "TTF_ERR_SIZE (File too large)";
        case TTF_ERR_OPEN: return "TTF_ERR_OPEN (Cannot open file)";
        case TTF_ERR_VER: return "TTF_ERR_VER (Unsupported version)";
        case TTF_ERR_FMT: return "TTF_ERR_FMT (Invalid format)";
        case TTF_ERR_NOTAB: return "TTF_ERR_NOTAB (Missing tables)";
        case TTF_ERR_CSUM: return "TTF_ERR_CSUM (Invalid checksum)";
        case TTF_ERR_UTAB: return "TTF_ERR_UTAB (Unsupported table)";
        case TTF_ERR_MESHER: return "TTF_ERR_MESHER (Mesh generation failed)";
        case TTF_ERR_NO_OUTLINE: return "TTF_ERR_NO_OUTLINE (No outline data)";
        case TTF_ERR_WRITING: return "TTF_ERR_WRITING (Write error)";
        default: return "UNKNOWN_ERROR";
    }
}

// Print font information
void print_font_info(const ttf_t* font, const char* font_name) {
    printf("=== Font Information: %s ===\n", font_name);
    printf("File: %s\n", font->filename ? font->filename : "Unknown");
    printf("Characters: %d\n", font->nchars);
    printf("Glyphs: %d\n", font->nglyphs);
    
    // Font metrics from head table
    printf("Font Revision: %.2f\n", font->head.rev);
    printf("Style Flags: %s%s%s%s%s%s%s\n",
           font->head.macStyle.bold ? "BOLD " : "",
           font->head.macStyle.italic ? "ITALIC " : "",
           font->head.macStyle.underline ? "UNDERLINE " : "",
           font->head.macStyle.outline ? "OUTLINE " : "",
           font->head.macStyle.shadow ? "SHADOW " : "",
           font->head.macStyle.condensed ? "CONDENSED " : "",
           font->head.macStyle.extended ? "EXTENDED " : "");
    
    // Font names
    if (font->names.family) printf("Family: %s\n", font->names.family);
    if (font->names.subfamily) printf("Subfamily: %s\n", font->names.subfamily);
    if (font->names.full_name) printf("Full Name: %s\n", font->names.full_name);
    if (font->names.version) printf("Version: %s\n", font->names.version);
    
    // Horizontal metrics
    printf("Ascender: %.2f\n", font->hhea.ascender);
    printf("Descender: %.2f\n", font->hhea.descender);
    printf("Line Gap: %.2f\n", font->hhea.lineGap);
    printf("Max Advance Width: %.2f\n", font->hhea.advanceWidthMax);
    
    printf("\n");
}

// Test glyph triangulation for a single character
void test_glyph_triangulation(ttf_t* font, uint32_t character, int font_index) {
    // Find the glyph for this character
    int glyph_index = ttf_find_glyph(font, character);
    if (glyph_index < 0) {
        return; // Character not found in font
    }
    
    ttf_glyph_t* glyph = &font->glyphs[glyph_index];
    
    // Try to triangulate the glyph
    ttf_mesh_t* mesh = NULL;
    int result = ttf_glyph2mesh(glyph, &mesh, TTF_QUALITY_NORMAL, TTF_FEATURES_DFLT);
    
    if (result == TTF_DONE && mesh) {
        // Calculate glyph dimensions
        float width = glyph->xbounds[1] - glyph->xbounds[0];
        float height = glyph->ybounds[1] - glyph->ybounds[0];
        
        printf("  Glyph[%d] Char=U+%04X '%c': %d vertices, %d triangles, %.2fx%.2f size, advance=%.2f\n",
               glyph->index, character, 
               (character >= 32 && character <= 126) ? (char)character : '?',
               mesh->nvert, mesh->nfaces,
               width, height, glyph->advance);
        
        ttf_free_mesh(mesh);
    } else if (result == TTF_ERR_NO_OUTLINE) {
        // This is common for space characters and some special characters
        printf("  Glyph[%d] Char=U+%04X '%c': No outline (whitespace/special)\n",
               glyph->index, character,
               (character >= 32 && character <= 126) ? (char)character : '?');
    } else {
        printf("  Glyph[%d] Char=U+%04X '%c': Triangulation failed - %s\n",
               glyph->index, character,
               (character >= 32 && character <= 126) ? (char)character : '?',
               ttf_error_to_string(result));
    }
}

// Test all glyphs in a font
void test_all_glyphs_in_font(ttf_t* font, int font_index, const char* font_name) {
    printf("=== Testing All Glyphs in %s ===\n", font_name);
    
    int successful_triangulations = 0;
    int no_outline_count = 0;
    int error_count = 0;
    int total_vertices = 0;
    int total_triangles = 0;
    
    // Choose appropriate test characters based on font type
    const uint32_t* test_chars;
    if (font_index == 3) { // system_icons.ttf
        test_chars = icon_test_chars;
    } else {
        test_chars = text_test_chars;
    }
    
    // Test specific characters first
    printf("Testing specific characters:\n");
    for (int i = 0; test_chars[i] != 0; i++) {
        test_glyph_triangulation(font, test_chars[i], font_index);
    }
    
    // Test ALL available characters in the font
    printf("\nTesting ALL available characters in font (%d total characters):\n", font->nchars);
    int chars_tested = 0;
    int progress_interval = font->nchars > 100 ? font->nchars / 10 : 25; // Show progress every 10% or every 25 chars
    
    for (int i = 0; i < font->nchars; i++) {
        // Show progress for large fonts
        if (font->nchars > 100 && (i % progress_interval == 0)) {
            printf("  Progress: %d/%d characters processed...\n", i, font->nchars);
        }
        uint32_t character = font->chars[i];
        int glyph_index = ttf_find_glyph(font, character);
        
        if (glyph_index >= 0) {
            ttf_glyph_t* glyph = &font->glyphs[glyph_index];
            
            // Try to triangulate
            ttf_mesh_t* mesh = NULL;
            int result = ttf_glyph2mesh(glyph, &mesh, TTF_QUALITY_NORMAL, TTF_FEATURES_DFLT);
            
            if (result == TTF_DONE && mesh) {
                successful_triangulations++;
                total_vertices += mesh->nvert;
                total_triangles += mesh->nfaces;
                
                float width = glyph->xbounds[1] - glyph->xbounds[0];
                float height = glyph->ybounds[1] - glyph->ybounds[0];
                
                // Only print details for successful triangulations to avoid too much output
                // For errors, we'll print them to see what's failing
                if (successful_triangulations < 10 || error_count < 20) {
                    printf("  [%d] U+%04X: %dv, %dt, %.1fx%.1f, adv=%.1f\n",
                           glyph->index, character, mesh->nvert, mesh->nfaces,
                           width, height, glyph->advance);
                }
                
                ttf_free_mesh(mesh);
            } else if (result == TTF_ERR_NO_OUTLINE) {
                no_outline_count++;
            } else {
                error_count++;
                // Always print errors to identify problematic glyphs
                printf("  [%d] U+%04X: ERROR - %s\n", glyph->index, character, ttf_error_to_string(result));
            }
            
            chars_tested++;
        }
    }
    
    // If we had many successful triangulations, show a sample of recent ones
    if (successful_triangulations > 10) {
        printf("\n  ... (showing first 10 successful triangulations, all %d were processed)\n", successful_triangulations);
    }
    
    printf("\n=== %s Summary ===\n", font_name);
    printf("Total characters in font: %d\n", font->nchars);
    printf("Total characters tested: %d\n", chars_tested);
    printf("Successful triangulations: %d (%.1f%%)\n", successful_triangulations, 
           chars_tested > 0 ? (100.0f * successful_triangulations / chars_tested) : 0.0f);
    printf("No outline (whitespace): %d (%.1f%%)\n", no_outline_count,
           chars_tested > 0 ? (100.0f * no_outline_count / chars_tested) : 0.0f);
    printf("Errors: %d (%.1f%%)\n", error_count,
           chars_tested > 0 ? (100.0f * error_count / chars_tested) : 0.0f);
    printf("Total vertices generated: %d\n", total_vertices);
    printf("Total triangles generated: %d\n", total_triangles);
    if (successful_triangulations > 0) {
        printf("Average vertices per glyph: %.1f\n", (float)total_vertices / successful_triangulations);
        printf("Average triangles per glyph: %.1f\n", (float)total_triangles / successful_triangulations);
    }
    printf("\n");
}

// Test a single font file
void test_font_file(const char* font_file, const char* font_name, int font_index) {
    printf("****************************************\n");
    printf("Loading Font: %s\n", font_file);
    printf("****************************************\n");
    
    ttf_t* font = NULL;
    int result = ttf_load_from_file(font_file, &font, false); // Load with full glyph data
    
    if (result != TTF_DONE) {
        printf("ERROR: Failed to load font %s - %s\n\n", font_file, ttf_error_to_string(result));
        return;
    }
    
    if (!font) {
        printf("ERROR: Font pointer is NULL for %s\n\n", font_file);
        return;
    }
    
    printf("SUCCESS: Font loaded successfully\n\n");
    
    // Print font information
    print_font_info(font, font_name);
    
    // Test glyph triangulation
    test_all_glyphs_in_font(font, font_index, font_name);
    
    // Clean up
    ttf_free(font);
    printf("Font memory freed successfully\n\n");
}

// Main test function
int main(void) {
    printf("=== vxGraphics TTF2Mesh Library Test ===\n");
    printf("TTF2Mesh Version: %s\n", TTF2MESH_VERSION);
    printf("Testing %d font files from assets folder\n", num_fonts);
    printf("This test does NOT use the vxGraphics engine\n\n");
    
    int fonts_loaded = 0;
    int fonts_failed = 0;
    
    // Test each font file
    for (int i = 0; i < num_fonts; i++) {
        test_font_file(font_files[i], font_names[i], i);
        
        // Check if file exists by trying a quick header-only load
        ttf_t* test_font = NULL;
        int result = ttf_load_from_file(font_files[i], &test_font, true);
        if (result == TTF_DONE) {
            fonts_loaded++;
            if (test_font) ttf_free(test_font);
        } else {
            fonts_failed++;
        }
    }
    
    printf("=== Overall Test Summary ===\n");
    printf("Font files tested: %d\n", num_fonts);
    printf("Successfully loaded: %d\n", fonts_loaded);
    printf("Failed to load: %d\n", fonts_failed);
    printf("\nTest Quality Settings Used:\n");
    printf("- TTF_QUALITY_NORMAL (%d points per circle)\n", TTF_QUALITY_NORMAL);
    printf("- TTF_FEATURES_DFLT (default features)\n");
    printf("\nThis test demonstrates ttf2mesh library capabilities:\n");
    printf("- Font file loading and validation\n");
    printf("- Font metadata extraction\n");
    printf("- Glyph discovery and indexing\n");
    printf("- Glyph outline triangulation\n");
    printf("- Mesh generation with vertex and triangle counts\n");
    printf("- Proper memory management\n");
    printf("\nFor full vxGraphics font integration, use other font tests\n");
    
    return 0;
}
