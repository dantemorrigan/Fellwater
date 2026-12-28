# Blackspire stone

The base colour is a new built-in ImageGen texture. The reference screenshot
guided the choice of material and scale. It was not used as a flat facade.
The project Real-ESRGAN NCNN Vulkan x4plus model takes pixels, not text.
Run it once on Ashlar.png with scale 4, tile 256, PNG output Ashlar_x4.png.
The relief and weathering are evaluated in the Unreal materials built by
Tools/blackspire.py.

## ImageGen prompt

Create a single square seamless PBR albedo texture for production quality Unreal Engine game asset. Entire image is a flat, perfectly orthographic scan of 5.6 by 5.6 metres of weathered medieval Gothic ashlar castle masonry, exact horizontal courses of unequal heights, 13 courses, offset running bonds of individually cut large rectangular blocks, many subtly varied 0.55 to 1.3 metre lengths. Tightly fitted thin dark recessed mortar, distinctly chipped eroded irregular rounded edges, tiny chisel lines, mineral grain, cracks, pores, pitted relief, fine sparse pale lichen specks, subtle damp staining. Realistic desaturated cool charcoal grey basalt with muted brown and slate variation, medium gray overall, readable dark seams. Ultra photorealistic high-frequency microdetail like a professional detailed 8K photogrammetry scan. Natural texture in every corner. Wrap seamlessly left right top bottom. Diffuse overcast cross polarized light, evenly lit, no vignette, no directional lighting, no cast shadows, no architectural features or trim, no horizon, no ivy, no text or borders.
