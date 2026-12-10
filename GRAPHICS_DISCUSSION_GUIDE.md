# Graphics Discussion Guide — Frontline 1944 HD Remaster

Short explanations of what is **actually implemented**, with Egyptian Arabic notes (بالمصري) for the
harder ideas. File names point to the code to show the professor.

## The frame, step by step (`src/main.cpp`)

1. **Shadow pass** – copy the baked village shadow map, draw the animated soldiers into it.
2. **HDR scene** – sky, terrain, buildings, soldiers into a floating-point MSAA framebuffer.
3. **Resolve** – average the MSAA samples into normal textures (colour + depth).
4. **Particles** – smoke, fire, dust drawn with blending on top.
5. **Post-process** – SSAO, bloom, then tone mapping + gamma into the window.
6. **Viewmodel + HUD** – rifle, hands, muzzle flash and HUD drawn last.

> بالمصري: بنرسم المشهد الأول في "ورقة" مخفية بدقة عالية (HDR)، وبعدين نعمل عليها تأثيرات زي الفلتر، وفي الآخر نحطها على الشاشة.

## Techniques

**Framebuffer (FBO)** – an off-screen image we render into instead of the window. We use RGBA16F
colour so values above 1.0 (the sun, fire) are kept. `src/post_process.cpp`.
> الـ FBO ده شاشة وهمية بنرسم عليها، والـ 16F معناها كل لون رقم عشري يقدر يعدي 1.

**HDR and tone mapping** – lighting is computed in real physical-like units (sun strength 2.6, fire
much brighter). The ACES curve in `shaders/composite.frag` compresses that range to 0–1 smoothly,
then gamma 2.2 converts linear light to monitor values. It is done **once**, to avoid double gamma.
> الـ tone mapping بيضغط الإضاءة القوية من غير ما الصورة "تتحرق" أو تبقى بيضا.

**PBR (physically based rendering)** – each surface has albedo, normal, roughness, metalness and AO.
Sunlight uses the Cook-Torrance BRDF: GGX distribution `D`, Smith geometry `G`, Schlick Fresnel `F`
(`shaders/basic.frag`). Energy is conserved: `kD = (1 - F)(1 - metal)`.
> الـ roughness بتحدد السطح ناعم بيلمع ولا خشن بيشتت النور.

**Image-based lighting** – the HDR sky texture has mipmaps; blurry levels act as light coming from
the whole sky (diffuse) and blurry reflections for rough surfaces. The split-sum BRDF approximation
(`environmentBRDF`) scales the reflection.
> بدل ما الإضاءة المحيطة تبقى لون ثابت، بناخدها من صورة السما نفسها.

**Normal mapping** – the normal texture stores small surface directions in tangent space (RGB → XYZ).
The tangent frame is built per pixel from screen derivatives (`perturbNormal`), so models need no
stored tangents. Press **N** to toggle.
> الـ normal map بتخلي الحجر شكله بارز من غير ما نزود مثلثات.

**Texture filtering** – mipmaps (`glGenerateMipmap`), trilinear filtering and 16× anisotropic
filtering (`src/texture.cpp`) keep the ground sharp at grazing angles without shimmering.

**Terrain blending** – one ground mesh, four materials chosen per pixel from the village plan
(street rectangles as signed distances), value-noise edges, height-aware blending (stones poke out
of the dirt), macro colour variation and wet puddles (lower roughness). `terrainSurface()`.
> الأرض مش texture واحدة؛ الشيدر بيقرر في كل بيكسل: حجر ولا تراب ولا عشب، حسب مكانه.

**Shadow mapping** – render depth from the sun (orthographic light matrix), then compare each pixel's
light-space depth. `sampler2DShadow` gives hardware 2×2 filtering; a rotated Poisson disk of 4/12/24
samples softens edges; a normal-offset bias removes acne. Soldiers are added every frame to a copy of
the static map using their **skinned** vertices, so the shadow follows the animation.
> بنصوّر المشهد من الشمس ونسجل العمق؛ لو البيكسل أبعد من اللي متسجل يبقى في ضل.

**Ambient occlusion (SSAO)** – `shaders/ssao.frag` rebuilds each pixel's 3D position from depth, tests
16 points in a hemisphere, and darkens pixels whose surroundings are blocked (corners, wall bases,
under sandbags). A 4×4 blur removes noise. Also cheap contact darkening near y = 0 in `basic.frag`.
> الـ AO بيضلّم الأركان والحتت المستخبية عشان المشهد ياخد عمق.

**Bloom** – bright pixels (> 2.2) are extracted, blurred with a separable Gaussian and added back.

**Particles** – CPU particles (position, velocity, age) rendered as camera-facing quads. Shapes come
from fractal noise in `shaders/particle.frag`; premultiplied alpha lets smoke (transparent) and fire
(additive) share one blend mode; depth is tested but not written; a copy of the depth buffer fades
quads where they touch geometry (soft particles). Sorted back-to-front.
> كل دخان أو شرارة هو مربع صغير دايمًا باصص للكاميرا، والشيدر بيرسم جواه شكل الدخان.

**Model transformations / MVP** – `model` places an object, `view` is the camera, `projection` gives
perspective. `WORLD_SCALE` (1.5) is applied in `scaleWorldModel`; the light matrix is divided by the
same scale so shadows line up.

**Skeletal animation** – `shaders/soldier.vert`: each vertex blends up to 4 bone matrices
(`palette`) by its weights (linear blend skinning).

**Photogrammetry and mesh optimisation** – photo-scanned ruins (up to 990 k triangles) were reduced
by Blender's collapse decimation to 25–90 k while keeping UVs; textures capped at 2048 px.
`asset_pipeline/optimize_model.py`, run with `blender --background`.
> الـ photogrammetry موديل معمول من صور حقيقية؛ بنقلل عدد المثلثات عشان اللعبة تفضل سريعة.

**Procedural geometry/shading** – terrain hills (`countrysideHeight`), the fallback rifle built from
prisms and cylinders, wood grain and steel speckle generated with noise in the shader.

## Likely professor questions

| Question | Short answer |
| --- | --- |
| Why an HDR framebuffer? | Real light ranges exceed 1.0; we keep them, then tone map once for bloom and correct exposure. |
| Where is gamma correction done? | Only in `composite.frag` (and in the viewmodel shaders, which draw after it). Textures are converted to linear with `pow(c, 2.2)`. |
| How do you avoid shadow acne? | Polygon offset in the depth pass + normal-offset + slope-scaled bias. |
| How are soldier shadows animated? | The same skinning shader draws soldiers into a per-frame copy of the static shadow map with the light matrix. |
| Why copy the static shadow map? | The village never moves; re-drawing 1 M+ triangles every frame would waste time. |
| What does MSAA do here? | Several coverage samples per pixel smooth edges; `glBlitFramebuffer` resolves them. |
| How does SSAO get normals? | From neighbouring depth values (cross product of position differences). |
| Why did textures need capping? | 27 textures at 4096² overflowed 4 GB VRAM; capping at 2048 gave ~10× FPS. |
| What were the blue specks during development? | The sun pixel (72 148) exceeded half-float range → Inf in mipmaps → NaN. Fixed by clamping sky luminance. |
| Is the sun direction arbitrary? | No, it's the brightest HDR pixel, clamped to 30–62° elevation. |
| What is not implemented? | Parallax mapping, SSR, TAA, volumetric fog. |
