# Aperture

2D and 3D games in [Flywheel](https://github.com/pmorphia/flywheel): a window, input, shapes,
sprites, text, cameras, meshes and glTF models with skeletal animation, physically based
materials, shadows, instancing, render targets, shaders, a sky with a day and night and
post-processing (sun rays, volumetric light, bloom, ambient occlusion, depth of field) and
passes for writing your own (the separate Vernier package is built on them),
animation in code (rigs, clips, blend spaces, layers, IK, hair and cloth physics, procedural
walking, and a built-in animation editor), models sculpted in code (smoothly blended shapes,
skinned bodies, and procedural materials), visual effects made in code (particles that
swirl, bounce, light, and trail; fire, smoke, explosions, magic, weather, sword trails, and
lightning), collision worlds with walking
bodies and pathfinding, sound placed in space and streamed music, and what
fighting games and other frame-exact games need: fixed-step ticks, input history with motion
inputs, frame data, hitstop, camera shake, and debug drawing. Drawn with OpenGL through SDL3.

Aperture is currently in its **beta** phase: version **2.13 (beta-13)**.

```flywheel
import aperture as ap

ap.open("Hello, Aperture", 800, 450)
var position = ap.center()
while ap.frame() do
    position = position + ap.steer() * (240 * ap.delta())
    ap.clear(ap.NAVY)
    ap.circle(position.x, position.y, 24, ap.ORANGE)
    ap.text("Arrow keys or WASD move the circle", 20, 20)
end
ap.close()
```

```sh
pulley add polymorphia.aperture     # in your project
flywheel game.fw                # or: flywheel --build game.fw -O3 -o game
```

## Requirements

- Flywheel 2.32 (beta-32) or newer: Aperture uses structs, native handles, `// flywheel:`
  build directives, the built-in `vector2`/`vector3`/`vector4` types and `vecmath` module, `.=`,
  and the `hot` module.
- SDL 3.2 or newer with its development files, found through `pkg-config sdl3` (Arch:
  `sdl3`; Debian/Ubuntu: `libsdl3-dev`; Fedora: `SDL3-devel`). Images (PNG, JPEG, BMP, TGA)
  load with any of them; PNG screenshots need SDL 3.4 (older versions save BMP).
- An OpenGL 3.3 driver.
- Only for `import aperture.ttf`: FreeType (`pkg-config freetype2`).

The native part is C compiled by Flywheel the first time a program imports Aperture, and
cached.

Games also build for the browser with `flywheel --web main.fw`, which writes `main.html` and its
files, drawing with WebGL 2 (it needs Emscripten at build time; SDL comes as an Emscripten port).
The game fills the browser window. See [the web](../flywheel/docs/web.md#aperture) for what
differs.

Developed and tested on Linux (X11, Wayland, and SDL's offscreen driver); the code uses nothing
Linux-specific, but Windows has not been run.

## The game loop

`ap.frame()` starts a frame: it shows what the previous one drew, reads input, advances the
clock, and returns `false` when the window should close. Everything is drawn between two
calls of it.

| | |
|---|---|
| `open(title, width, height, options = 0)` | open the window; options add up: `RESIZABLE`, `FULLSCREEN`, `NO_VSYNC`, `HIDDEN`, `MSAA`, `BORDERLESS`, `SEE_THROUGH` |
| `frame()`, `quit()`, `close()` | next frame; ask the loop to end; close and free everything |
| `delta()`, `time()`, `fps()`, `frame_count()` | seconds for the last frame; seconds since opening; frame rate; frames so far |
| `target_fps(rate)`, `vsync(on)` | limit the frame rate |
| `width()`, `height()`, `size()`, `center()` | the drawing area |
| `virtual_size(width, height)` | draw in a fixed coordinate space scaled to fit the window (letterboxed) |
| `set_title`, `set_size`, `fullscreen`, `show_cursor`, `capture_mouse` | the window |
| `collector_time(seconds)` | how long each `frame()` may spend collecting garbage cycles (default 1 ms) |

Multiply speeds by `delta()` so the game runs the same at any frame rate.

### See-through windows

`SEE_THROUGH` opens a window the desktop shows through wherever what is drawn is not opaque:
clear with `TRANSPARENT` and draw. With `BORDERLESS` and the size of `desktop_area()`, it is
an overlay for desktop toys, pets, and widgets that live on the real desktop, and
`input_areas(rects)` lets clicks outside the parts you draw fall through to the windows
behind:

```flywheel
var desktop = ap.desktop_area()
ap.open("Pet", int(desktop.w), int(desktop.h), ap.BORDERLESS + ap.SEE_THROUGH)
ap.keep_on_top(true)
while ap.frame() do
    ap.input_areas([pet.bounds()])      # only the pet catches the mouse
    ap.clear(ap.TRANSPARENT)
    pet.draw()
end
```

| | |
|---|---|
| `input_areas(rects)`, `input_everywhere()`, `is_see_through()` | which parts take the mouse (false when the system cannot shape the window) |
| `desktop_area()` | the usable part of the screen, without panels; works before `open` |
| `move_window(x, y)`, `window_position()`, `keep_on_top(on)` | placing the window (Wayland desktops place windows themselves) |

It needs a compositing desktop: any Wayland desktop, or X11 with a compositor running.

Run a game with `flywheel --hot game.fw` and edit its code while it plays: `frame()` switches
to the new functions within a frame of the recompile, keeping the game's state (see
[hot reload](https://github.com/pmorphia/flywheel/blob/main/docs/tooling.md#hot-reload)).

### Fixed steps

Fighting games, rhythm games, and anything with replays or netcode count time in ticks, not
seconds. `tick(rate)` runs game logic at exactly `rate` ticks a second whatever the frame
rate: a frame runs it as many times as the time that passed needs (none when frames come
faster, several when they come slower):

```flywheel
while ap.frame() do
    while ap.tick(60) do
        update()            # exactly 1/60 s of game time, every time
    end
    draw(ap.alpha())        # 0..1 between the last tick and the next, for smooth drawing
end
```

Inside a tick, `delta()` is exactly the step, and `key_pressed`, `pad_pressed`,
`mouse_pressed`, and their `released` twins compare with the previous tick, so a press lands
on exactly one tick. `tick_count()`, `step()`, and `ticking()` tell where you are. A frame runs
at most 8 ticks; a longer stall is dropped instead of caught up. `fixed_delta(seconds)` makes
every frame count as exactly that long, for recording video and deterministic tests.

### Hitstop and shake

| | |
|---|---|
| `hitstop(ticks)`, `frozen()` | freeze the action on impact: while `frozen()`, skip movement and animation but keep reading input, so it buffers |
| `shake(strength, ticks = 12)` | shake the camera by up to `strength` pixels, fading out; `begin_camera` and `begin_3d` apply it themselves |
| `shake_offset()`, `shaking(on)` | the current offset, for drawing without a camera; turn shaking off (for players who want less motion) |

Both count down in ticks (per frame in a game that does not use ticks). The shake pattern
depends only on the tick count, so replays shake the same way.
## Values

`vector2`, `vector3`, `Color`, `Rect`, `Camera2D`, `Camera3D`, and `Ray` are structs: they are
copied like numbers and cost nothing to create, so `position + velocity * dt` in a loop over
ten thousand things allocates nothing, and an array of them is one contiguous block.

Points and directions are Flywheel's built-in `vector2`, `vector3`, and `vector4`, which every
program has without an import, so vectors from other libraries pass straight in. Write them
as calls or as markup: `vector3(1, 2.5, z)`, `<vector3 1 2.5 0>`, `<vector3 y=1>`. `Mat4` and
`Quat` are Flywheel's [vecmath](https://github.com/pmorphia/flywheel/blob/main/stdlib/README.md#vecmath)
types, re-exported as `ap.Mat4` and `ap.Quat`.

- `vector2`, `vector3`, `vector4`: `+ - * /`, unary `-`, `==`, `length`, `normalized`, `dot`,
  `distance`, `lerp`, `scaled`, `min`, `max`, `clamp`; `vector2` and `vector3` also have
  `toward`, `limited`, `reflected`, and `angle_to`; `vector3` has `cross`; `vector2` has
  `angle`, `rotated`, `cross` (a number), and `vector2.from_angle(degrees)`. Moves like
  `up(n)`, `right(n)`, `forward(n)` return a moved copy, and `v .= normalized()` updates `v`
  itself. In 2D, y points down, so `up()` (+y) moves down the screen and angles turn clockwise.
- `Color(r, g, b, a = 255)`: `fade(opacity)`, `lerp`, `brightness`, `packed`. `hex("#ff8800")`
  and `hsv(hue, saturation, value)` make colors; `WHITE`, `BLACK`, `RED`, `ORANGE`, `YELLOW`,
  `GREEN`, `LIME`, `CYAN`, `BLUE`, `NAVY`, `PURPLE`, `PINK`, `BROWN`, `SKY`, `GRAY`,
  `LIGHT_GRAY`, `DARK_GRAY`, and `TRANSPARENT` are ready.
- `Rect(x, y, w, h)`: `contains`, `overlaps`, `intersection`, `center`, `moved`, `grown`,
  `right`, `bottom`, and `Rect.centered(center, w, h)`.

Whole numbers can be written without `.0` wherever a number is expected: `ap.rect(10, 10, 50,
50)`.

## Input

| | |
|---|---|
| `key_down(key)`, `key_pressed(key)`, `key_released(key)` | held; went down this frame; went up this frame. Keys are `KEY_A` … `KEY_Z`, `KEY_0` … `KEY_9`, `KEY_SPACE`, `KEY_ENTER`, `KEY_ESCAPE`, `KEY_LEFT`, `KEY_F1`, … |
| `any_key()`, `key_named("Space")`, `key_name(key)`, `typed()` | any key pressed; keys by name; text typed this frame |
| `mouse()`, `mouse_delta()`, `wheel()` | position, motion, and scrolling as `vector2` |
| `mouse_down(button = MOUSE_LEFT)`, `mouse_pressed`, `mouse_released` | buttons |
| `pad_connected(pad = 0)`, `pad_axis(axis)`, `pad_stick(right = false)`, `pad_down(button)`, `pad_pressed(button)`, `pad_rumble(low, high, seconds)` | gamepads: `PAD_SOUTH`, `PAD_START`, `AXIS_LEFT_X`, … |
| `steer()` | the direction from arrow keys, WASD, the d-pad, or the left stick, at most 1 long |
| `send_key(key, down)`, `send_mouse(position, button, down)` | synthetic input for tests and replays |

### Input history

`Inputs` is one player's controls with a history of the last ticks (30 by default), for
fighting-game input. Directions use numpad notation as seen by a player facing right (6
forward, 4 back, 2 down, 3 down-forward, 5 neutral); `face(-1)` mirrors them for a player
facing left, so `"236"` is always toward the opponent.

```flywheel
var p1 = ap.Inputs(60)                                  # 60 ticks of history
p1.directions(ap.KEY_W, ap.KEY_S, ap.KEY_A, ap.KEY_D)   # the d-pad and left stick count too
p1.button("punch", ap.KEY_J, ap.PAD_WEST)
p1.button("kick", ap.KEY_K, ap.PAD_SOUTH)
while ap.frame() do
    while ap.tick(60) do
        p1.face(1 if me.x < them.x else -1)
        p1.update()
        if p1.motion("236") and p1.buffered("punch") do
            p1.consume("punch")
            fireball()
        else if p1.double_tap("6") do
            dash()
        end
    end
end
```

| | |
|---|---|
| `update()` | read the devices for this tick (once per tick) |
| `direction(ago = 0)`, `holding("4")` | numpad direction; whether one is held ("4" counts 1, 4, 7) |
| `held(name)`, `pressed(name)`, `released(name)` | a button this tick |
| `buffered(name, window = 5)`, `consume(name)` | a press within the last ticks that has not been used, so a press slightly early still counts; use it up |
| `motion("236", window = 15)` | a motion, in order, with other directions allowed between: `"236"`, `"214"`, `"623"`, `"41236"`, ... |
| `charged("4", ticks = 45, grace = 8)` | held back (or down) long enough, released no more than `grace` ticks ago |
| `double_tap("6", window = 12)` | the second tap of a dash, on its tick |
| `held_for("2")` | ticks in a row a direction has been held |
| `code()`, `feed(direction, buttons)`, `feed_code(code)` | one tick as a number, for netcode and replays: send `code()`, and `feed_code` the other side's instead of `update()` |
| `lines(count)`, `draw(x, y)` | the history as text, newest first, and an input display |
| `face(facing)`, `clear()` | which way the player faces; forget the history (a new round) |

Left and right together cancel; up wins over down. Up to 16 buttons.
## Drawing in 2D

Positions are in pixels from the top left; angles are degrees, clockwise.

| | |
|---|---|
| `clear(color)` | fill the drawing area |
| `rect(x, y, w, h, color)`, `fill(rect, color)`, `rect_lines(x, y, w, h, thickness, color)`, `outline(rect, thickness, color)` | rectangles |
| `gradient(x, y, w, h, top, bottom)`, `gradient_across(…, left, right)` | shaded rectangles |
| `line(x1, y1, x2, y2, thickness, color)`, `segment(from, to, thickness, color)` | lines |
| `circle(x, y, radius, color)`, `circle_lines(…, thickness, color)`, `ellipse`, `sector`, `arc` | round things |
| `triangle(a, b, c, color)`, `polygon(points, color)`, `path(points, thickness, color, closed)` | polygons |
| `push()`, `translate(x, y)`, `rotate(degrees)`, `scale(x, y)`, `pop()` | transform what is drawn until `pop()` |
| `begin_camera(camera)`, `end_camera()`, `camera_at(target, zoom)`, `to_world(camera, point)`, `to_screen(camera, point)` | a scrolling, zooming, rotating view |
| `blend(BLEND_ADD)`, `clip(rect)`, `unclip()` | glows; drawing limited to a rectangle |

Shapes and sprites are batched: thousands of them per frame are one or a few draw calls.

### Textures and sprites

```flywheel
var ship = ap.load_texture("ship.png", false)        # false keeps pixel art crisp
ap.sprite(ship, 100, 80)                             # top left at (100, 80)
ap.sprite_at(ship, position, angle, 2)               # centered, rotated, twice the size
ap.sprite_part(sheet, sheet.cell(3, 16, 16), ap.Rect(x, y, 32, 32))   # one cell of a sheet
```

`make_texture(width, height, function(int x, int y) returns Color …)` paints a texture in
code. Textures have `width`, `height`, `size()`, `bounds()`, `cell(index, w, h)`,
`smooth(on)`, `repeat(on)`, and `free()` (they are also freed when no longer referenced).

`Animation(sheet, cell_w, cell_h, frames, rate)` plays cells of a sheet (`update()`,
`draw(position, scale, flip)`), and `Tilemap(columns, rows, tile_size)` holds a grid of tiles
with `get`, `set`, `at(position)`, `blocked(rect)`, `slide(body, motion)` for movement that
stops at walls, and `draw(sheet, cell_size)`.

### Text

`text(content, x, y, size = 16, color = WHITE, font = null)` draws with the built-in 5x7
pixel font (with descenders on g j p q y), which needs no file. `text_centered` and `measure` do what they say.
`import aperture.ttf` adds `ttf.load_font("font.ttf", 48)` for TrueType and OpenType fonts,
and `Font.from_grid(texture, cell_w, cell_h)` makes a font from a sheet of characters. Fonts
cover ASCII and Latin-1.

### Canvases and shaders

A `Canvas(width, height)` is an off-screen drawing area: `draw_to(canvas)` … `draw_to_window()`,
then draw `canvas.texture` like any other. Draw a small canvas scaled up for a pixel-perfect
low-resolution game, or run the whole frame through a shader:

```flywheel
var waves = ap.Shader("vec4 effect(vec4 color, sampler2D image, vec2 uv) { uv.x += sin(uv.y * 40.0 + u_time * 4.0) * 0.01; return texture(image, uv) * color; }")
ap.use_shader(waves)
ap.sprite(canvas.texture, 0, 0)
ap.no_shader()
```

A shader defines `effect` in GLSL; `u_time` and `u_resolution` are provided, and its own
uniforms are set with `set`, `set_vec2`, `set_vec3`, and `set_color`. (In Flywheel strings a
brace with a space beside it is a literal brace.)

`screenshot("shot.png")` saves the drawing area and `read_pixel(x, y)` reads one pixel.

## Drawing in 3D

Y is up, and one unit is whatever you decide. 3D drawing happens between `begin_3d(camera)`
and `end_3d()`; 2D drawing after it lands on top, for the HUD.

```flywheel
var crate = ap.cube(1, 1, 1)
var camera = ap.Camera3D(<vector3 4 3 6>, <vector3 0 0.5 0>)
ap.sun(<vector3 -0.5 -1 -0.3>)

while ap.frame() do
    ap.clear(ap.SKY)
    ap.begin_3d(camera)
    ap.grid(10, 1)
    ap.draw(crate, <vector3 0 0.5 0>, ap.ORANGE, vector3(0, ap.time() * 45, 0))
    ap.end_3d()
    ap.text("{int(ap.fps())} fps", 10, 10)
end
```

| | |
|---|---|
| `Camera3D(position, target, up, fov = 60, near, far)` | a view; `fov <= 0` is a flat (orthographic) view `-fov` units tall. `orbit(target, yaw, pitch, distance)` and `look(position, yaw, pitch)` build cameras for orbiting and first-person views |
| `cube`, `sphere`, `plane`, `cylinder`, `cone`, `torus` | built-in meshes |
| `load_mesh("model.obj")` | the geometry of a Wavefront OBJ file as one mesh (`load_model` keeps its materials) |
| `MeshBuilder()` | your own meshes: `vertex(position, normal, uv)`, `triangle`, `quad`, `color`, `smooth`, `build` |
| `draw(mesh, position, tint, rotation, size, texture, material)` | draw a mesh; rotation is degrees around x, y, z |
| `draw_material(mesh, material, position, rotation, size, tint)` | draw a mesh with a material |
| `draw_many(mesh, transforms, material, colors, tint, texture)`, `transform(position, rotation, size)` | instancing: one call draws a mesh at every `Mat4` in a list, each tinted by its own color when `colors` has one per transform |
| `push_3d()`, `translate_3d`, `rotate_3d(degrees, axis)`, `scale_3d`, `pop_3d()` | nested transforms |
| `ambient(color)`, `sun(direction, color)`, `light(index, position, color, range)`, `light_off(index)`, `lighting(on)`, `shine(strength, tightness)` | lights: ambient, one directional, eight point lights, highlights |
| `fog(color, start, finish)`, `no_fog()` | distance fog |
| `line_3d`, `grid`, `box_lines`, `billboard(texture, position, height, tint)` | lines and camera-facing sprites |
| `wireframe(on)`, `cull(on)`, `depth_write(on)` | render state |
| `project(point)`, `visible(point)`, `screen_ray(position)` | where a point appears on screen; the ray under the mouse |
| `Ray.hits_sphere`, `hits_box`, `hits_plane`; `boxes_overlap`, `spheres_overlap` | picking and simple overlap tests (see [Collision](#collision) for levels) |

### Models and animation

`load_model(path)` reads glTF 2.0 (`.gltf` with its buffers and images, or a single `.glb`)
and Wavefront OBJ with its MTL materials. A model keeps its node tree, meshes, materials, and
textures; glTF models also keep their skins (skeletal meshes, up to 256 joints and four per
vertex) and animations.

```flywheel
var hero = ap.load_model("hero.glb")
print(hero.animations())                   # ["Idle", "Walk", "Run"]

while ap.frame() do
    hero.play("Walk", ap.time())           # pose it as the clip is that far in
    hero.blend("Run", ap.time(), speed)    # and mix another in (0 to 1)
    ap.begin_3d(camera)
    ap.draw_model(hero, position, ap.WHITE, vector3(0, heading, 0))
    var hand = hero.node_transform("hand_r")
    ap.draw(sword, position + hand.transform_point(vector3()))
    ap.end_3d()
end
```

| | |
|---|---|
| `draw_model(model, position, tint, rotation, size, material)` | draw in the current pose; a material replaces the model's own |
| `draw_model_many(model, transforms, colors, tint, material)` | instancing, all in the same pose |
| `play(name, time, loop = true)`, `blend(name, time, weight, loop)`, `rest()` | pose from animations: linear, step, and cubic spline keys for translation, rotation, and scale |
| `animations()`, `has_animation(name)`, `length(name)` | its clips |
| `nodes()`, `node_transform(name)`, `node_position(name)`, `node_rotation(name)` | its parts and bones, in the current pose, for attaching things |
| `turn_node(name, quat)`, `move_node(name, position)` | pose a node by hand after `play`: a head that looks at the player |
| `materials()`, `triangles()`, `low()`, `high()`, `size()` | its materials (to change) and its size |

glTF features read: every accessor type (normalized and sparse included), interleaved
buffers, data URIs, triangle strips and fans, node matrices or translation, rotation, and
scale, the default scene, metallic-roughness materials with all five texture maps, samplers,
alpha modes, double-sided materials, `KHR_materials_emissive_strength`, and
`KHR_materials_unlit`. Not read: morph targets, cameras, lights, texture coordinate sets
other than the first, compressed meshes (Draco, meshopt), and KTX2/WebP textures. A file
that requires an extension that is not read fails to load with its name.

### Materials

A `Material` lights a surface physically (metallic-roughness, in linear color): a base color
and texture, `metallic` 0 to 1, `roughness` 0 to 1, and optional maps.

```flywheel
var gold = ap.Material(ap.hex("#ffc850"), 1, 0.3)            # color, metallic, roughness
var bricks = ap.Material(ap.WHITE, 0, 0.85, ap.load_texture("bricks.jpg"))
bricks.normal_map(ap.load_texture("bricks_normal.png"))
ap.draw_material(ap.cube(), bricks, <vector3 0 0.5 0>)
```

| | |
|---|---|
| `color(c)`, `surface(metallic, roughness)`, `texture(t)` | the base |
| `normal_map(t, strength)` | tangent-space normal map (OpenGL convention, green up); tangents come from the model or are computed |
| `surface_map(t)` | roughness in green, metallic in blue (glTF's layout) |
| `glow(color, strength)`, `glow_map(t)` | light of its own |
| `occlusion_map(t)` | ambient occlusion in red |
| `cutoff(alpha)`, `transparent(on)`, `two_sided(on)`, `unlit(on)` | cut-outs, see-through surfaces (drawn after opaque ones), back faces, no lighting |

Meshes drawn without a material keep the simpler lighting (`shine` sets their highlights).
Materials from MTL files use `Kd`, `d`/`Tr`, `Ns` (as roughness), `Ke`, the PBR extension's
`Pr` and `Pm`, and the `map_Kd`, `map_Bump`/`norm`, `map_Ke`, and `map_Pr` textures.

### Shadows

The sun casts shadows through a shadow map. `scene_3d(camera, scene, radius)` draws a scene
function twice, into the shadow map around the camera's target and then through the camera:

```flywheel
ap.shadows(true)                            # resolution 2048, strength 0.75
while ap.frame() do
    ap.clear(ap.SKY)
    ap.scene_3d(camera, function()
        if not ap.casting_shadows() do      # the ground casts none
            ap.draw(ground, vector3())
        end
        ap.draw_model(hero, position)
    end, 20)
end
```

`begin_shadows(center, radius)` ... `end_shadows()` draws the shadow map by hand, before
`begin_3d`. Shadows fall within `radius` of the center: smaller is sharper. Lines and
billboards cast no shadows, and cut-out materials leave holes in them. `shadow_softness(texels)`
widens the soft edge of shadows.

### Sky and effects

A `Sky` draws a sky behind the 3D scene (gradient, sun disc and glow, moon, stars, clouds
that drift) and lights the world from it. `time(hours)` sets everything for an hour of the day,
including the sun's direction and color and the ambient light; every field can also be set by
hand. An `Effects` turns 3D into high dynamic range light finished by post-processing; every
field changes live and 0 switches an effect off. Together they give the look of a shader pack
for a block game:

```flywheel
var sky = ap.Sky()
sky.time(7.5)                               # early morning
sky.clouds = 0.5
ap.use_sky(sky)

var fx = ap.Effects.preset("vibrant")       # realistic, vibrant, cinematic, dreamy, noir, retro
fx.sunrays = 0.9
fx.volumetric = 0.8
ap.use_effects(fx)

leaves.sway(0.08)                           # a Material that moves in the wind
lake.water(true, 1, 2)                      # a Material that ripples and reflects the sky

while ap.frame() do
    sky.time(sky.hours + ap.delta() * 0.05)   # the day passing
    ap.scene_3d(camera, scene, 40)
end
```

| | |
|---|---|
| `Sky()`, `use_sky(sky)`, `no_sky()` | `zenith`, `horizon`, `ground`, `glow`; `toward_sun`, `sun_color`, `sun_brightness`, `sun_size`; `moon_*`; `clouds` (cover), `cloud_opacity`, `cloud_scale`, `cloud_speed`, `cloud_softness`, `cloud_detail`, `cloud_color`; `stars`; `light` (how much the sky lights the world); `path_heading`, `path_tilt` (the sun's path); `lights_world`; `color_at(direction)` |
| `Effects()`, `Effects.preset(name)`, `use_effects(fx)`, `no_effects()` | post-processing for everything between `begin_3d` and `end_3d`; the HUD after it is untouched |
| `exposure`, `auto_exposure`, `adaptation`, `tonemap` | brightness, eye adaptation, and the tone curve (`TONEMAP_ACES`, `FILMIC`, `AGX`, `REINHARD`, `NONE`) |
| `contrast`, `saturation`, `vibrance`, `warmth`, `shadow_tint`, `highlight_tint`, `split` | color grading |
| `bloom`, `bloom_threshold`, `bloom_spread` | glow around bright light |
| `sunrays`, `sunray_length`, `sunray_decay` | rays streaming from the sun past trees and walls |
| `volumetric`, `fog_density`, `fog_falloff`, `fog_base`, `scatter`, `volumetric_far`, `volumetric_steps` | light shafts in the air, shadowed by the shadow map |
| `ao`, `ao_radius` | ambient occlusion in corners and creases |
| `haze`, `haze_falloff`, `haze_base`, `haze_color` | distance fading into the sky, thicker low down |
| `depth_of_field`, `focus`, `focus_range` | blur away from the focus (0 focuses on the middle of the view) |
| `vignette`, `grain`, `aberration`, `sharpen`, `smooth_edges` | the lens |
| `Material.sway(amount, speed, anchored)`, `Material.water(on, waves, size, speed)` | leaves and grass in the wind; water with waves, reflections of the sky, and a sun glint |

### Passes

For post-processing of your own (and for packages such as Vernier, which is made of them), 3D
drawing can be **captured**: with `capture(true)`, everything between `begin_3d` and `end_3d`
goes into a picture of the light (linear, brighter than white where it is), a depth texture,
and what each pixel's surface is: its **mark**, normal, roughness, and metalness. `end_3d`
leaves them there, and **passes** (full-screen fragment shaders) read them, write into
**buffers**, and finally onto the screen:

```flywheel
ap.capture(true)
var outline = ap.Pass("uniform vec3 u_ink; vec4 pass(vec2 uv) { " +
    "vec3 c = texture(u_scene, uv).rgb; c = pow(c / (c + 1.0), vec3(1.0 / 2.2)); " +
    "bool edge = mark_at(uv) != mark_at(uv + vec2(u_texel.x, 0.0)); " +
    "return vec4(edge ? u_ink : c, 1.0); }")
outline.set_vec3("u_ink", <vector3 1 0.8 0>)

while ap.frame() do
    ap.begin_3d(camera)
    draw_world()
    ap.mark(1)                    # the hero gets an outline
    hero.draw()
    ap.mark(0)
    ap.end_3d()
    outline.run()                 # onto the window
end
```

A pass defines `vec4 pass(vec2 uv)` in GLSL (330). It is given:

| | |
|---|---|
| `u_scene`, `u_depth`, `u_info`, `u_shadow_map` | the captured light, depth, surface info, and the sun's shadow map |
| `u_input0` to `u_input7` | what `input(slot, buffer)`, `input_texture(slot, texture)`, or `input_scene(slot)` gave it |
| `u_resolution`, `u_texel`, `u_scene_size`, `u_scene_texel` | the size of what it writes, and of the scene |
| `u_time`, `u_delta`, `u_frame` | time |
| `u_viewproj`, `u_inverse`, `u_view`, `u_projection`, `u_previous_viewproj`, `u_eye`, `u_previous_eye`, `u_near`, `u_far` | the camera, this frame and the last |
| `u_toward_sun`, `u_sun_light`, `u_ambient_light`, `u_fog_light`, `sky_at_direction(d, clouds, discs)` | the light |
| `depth_at`, `sky_at`, `world_at`, `ray_at`, `linear_depth`, `view_depth`, `distance_at` | where things are |
| `normal_at`, `mark_at`, `rough_at`, `metal_at`, `info_at` | what they are |
| `project(world)`, `previous_uv(uv)`, `sunlit_at(world)` | where a point shows, where a pixel was last frame, whether the sun reaches a point |
| `luma`, `ign`, `hash12`, `hash22`, `PI` | helpers |

| | |
|---|---|
| `capture(on)`, `capturing()`, `scene_size()` | capturing 3D for passes (instead of drawing it, or Effects) |
| `mark(n)`, `current_mark()` | what 3D drawing marks its surfaces with (0 to 255; 0 unmarked) |
| `after_3d(callback)` | a function run after every `end_3d` while capturing (how Vernier runs) |
| `Buffer(width, height, format, smooth, mipmaps)` | a picture for passes: `BUFFER_COLOR` (8 bits), `BUFFER_HDR` (half floats), `BUFFER_FLOAT`; `resize`, `clear`, `update_mipmaps`, `pixel(x, y)` (read back, for tests and tiny results), `width()`, `height()` |
| `Pass(source)` | `set(name, x)`, `set_int`, `set_bool`, `set_vec2`, `set_vec3`, `set_vec4`, `set_color` (linear or not), `set_matrix`, `set_array(name, components, values)`; `input`, `input_texture`, `input_scene`, `input_none`; `run(into, blend)` into a buffer, or onto the window or canvas with `into` null; `blend` is `BLEND_REPLACE`, `BLEND_ADD`, `BLEND_ALPHA`, or `BLEND_MULTIPLY` |

Passes run outside 3D drawing, and a pass cannot read the buffer it writes: use two in turn.
Buffers keep their contents between frames, so a pass can read last frame's result.

## Animation

Characters can be built, animated, and given secondary motion entirely in code, with no
modelling program. A `Rig` is a skeleton of bones with parts (meshes or models) and skins
(sculpted bodies, see [Sculpting](#sculpting)) drawn on them. `humanoid()` builds a
ready-made person, and `humanoid_moves()` gives it idle, walk,
run, jump, fall, land, wave, attack, and dance clips. `Rig.from_model(model)` makes a rig
from a glTF model's nodes instead, so the same tools pose imported characters
(`rig.drive(model)` before `draw_model`).

```flywheel
var hero = ap.humanoid(1.8)
var moves = ap.humanoid_moves()
var cape = ap.Cloth(10, 14, 0.5, 0.9)
hero.cape(cape, "chest", <vector3 0.18 0.18 -0.12>, <vector3 -0.18 0.18 -0.12>)
hero.bone("tail_1", "head", <vector3 0 0.2 -0.12>)      # a ponytail
hero.bone("tail_2", "tail_1", <vector3 0 -0.1 0>)
hero.dangle(["tail_1", "tail_2"], 0.15)

var anim = ap.Animator(hero)
anim.add("idle", moves["idle"])
anim.blend_space("move", "speed", [moves["walk"], moves["run"]], [1.4, 4.0])
anim.add("jump", moves["jump"])
anim.layer("arms", "chest")                  # the upper body, over whatever the legs do
anim.smoothing = 0.05

while ap.frame() do
    anim.set("speed", velocity.length())
    anim.play("move" if velocity.length() > 0.1 else "idle", 0.25)
    if ap.key_pressed(ap.KEY_E) do
        anim.play_layer("arms", moves["wave"])
    end
    anim.update()
    hero.place(position, heading)
    hero.look_at(["neck", "head"], target, 0.8)            # procedural touches after
    hero.reach("thigh_l", "shin_l", "foot_l", step_l, knee_hint)
    hero.simulate()                                        # hair and cape
    ap.scene_3d(camera, function() hero.draw() end, 20)
end
```

| | |
|---|---|
| `Rig()`, `bone(name, parent, offset, rotation)`, `part(bone, mesh, material, offset, rotation, size)`, `attach(bone, model, ...)`, `remove_parts`, `collider(bone, radius, start, finish)` | build a skeleton and dress it; colliders keep cloth and hair off the body |
| `skin(shape, material, detail, blend)`, `skins`, `rest_matrices()` | one sculpted body that bends with the bones (see [Sculpting](#sculpting)) |
| `capsule(radius, height)`, `limb(length, top, bottom)` | rounded meshes for bodies and tapered limbs |
| `place(position, heading, size)`, `draw()`, `draw_bones()`, `matrix(bone)`, `position(bone, local)`, `direction(bone, axis)` | where it stands, and where its bones are in the world (to attach swords and effects) |
| `turn(bone, degrees, weight)`, `shift(bone, offset)` | adjust the pose by hand |
| `look_at(chain, target, weight)`, `aim(bone, target)` | heads and eyes that follow, spread over a chain |
| `reach(upper, lower, last, target, pole)`, `chain_reach(chain, target)` | two-bone IK (feet on stairs, a hand on a door) and longer chains (FABRIK) |
| `dangle(chain, stiffness, damping, gravity)` | hair, tails, ears, and scarves that lag, swing, and settle; `rig.wind` blows them |
| `cape(cloth, bone, left, right)`, `simulate(dt)` | cloth hung from a bone; `simulate` moves dangles and capes |
| `Cloth(columns, rows, width, height)` | a cloth on its own (flags, banners, curtains): `place`, `pin`, `pin_top`, `pin_column`, `wind`, `turbulence`, `stretch`, `bend`, `drag`, `sphere`/`capsule`/`floor` colliders, `drape_over(world)`, `update`, `draw(material)` |
| `Clip(name, length, loop)`, `key(bone, time, degrees, ease)`, `move`, `grow`, `pose(time, turns, moves)`, `event(time, name)` | keyframed clips on smooth curves, with easing per key (`EASE_SMOOTH`, `LINEAR`, `STEP`, `IN`, `OUT`, `IN_OUT`, `BACK`, `ELASTIC`, `BOUNCE`) |
| `mirrored()`, `copy()`, `Clip.from_model(model, animation, rig)` | the left and right swapped; a model's own animation as a clip |
| `overlap(chain, delay)` | follow-through: each bone of a chain moves a little after the one before |
| `Gait(rig, body)`: `leg`, `arm`, `update(velocity)`, `stepped()` | procedural walking for any number of legs (see [Walking](#walking)) |
| `save_clips(path, clips)`, `load_clips(path)` | clips as TOML; loaded files reload in place while the game runs when they change |
| `Animator(rig)`: `add`, `blend_space(name, parameter, clips, at)`, `set`, `play(name, fade)`, `state`, `progress`, `finished` | a state machine with crossfades; blend spaces keep their clips in step |
| `layer(name, bone, additive)`, `play_layer`, `stop_layer`, `on(event, callback)`, `events()`, `smoothing`, `speed` | layers for part of the body; events such as footsteps |
| `Spring(value, frequency, damping)`, `Spring3`, `ease(kind, t)`, `euler`, `euler_of` | smooth followers for leaning, bobbing, and cameras |

`examples/beta-6-animator.fw` is an animation editor built on these: pick a bone and drag to
turn it, key poses on a timeline, change easing, see the keys around as ghosts, mirror clips,
undo, and save to a TOML file a game loads with `load_clips` (and reloads as you save).

## Sculpting

Models can be made in code, as well as loaded. A `Shape` is a solid described by its
distance from any point (a signed distance field), so shapes join with smooth seams instead of
intersecting like stacked primitives, carve into each other, bend, twist, roughen with noise,
and carry their own colors. `mesh()` turns one into a smooth mesh with its creases shaded,
and `Rig.skin()` turns one into a body that bends with a rig's bones. Start from
`ap.sculpt` (`var s = ap.sculpt`); every method returns a new shape.

```flywheel
var s = ap.sculpt
var orange = ap.hex("#d2702e")
var body = s.ellipsoid(<vector3 0.11 0.11 0.28>, <vector3 0 0.44 0>)
var head = s.ellipsoid(<vector3 0.085 0.08 0.09>, <vector3 0 0.63 0.36>)
var snout = s.capsule(<vector3 0 0.61 0.42>, <vector3 0 0.59 0.55>, 0.045, 0.017)
var ear = s.cone(0.04, 0.004, 0.11, 0.008).turn(<vector3 -10 0 -18>).move(<vector3 0.05 0.73 0.34>)
var leg = s.capsule(<vector3 0.075 0.4 0.15>, <vector3 0.075 0.03 0.15>, 0.04, 0.022)
var torso = body.paint(orange).fade(ap.hex("#f2e8da"), 0.4, 0.33)       # a pale belly
var face = head.add(snout, 0.035).add(ear.mirror(), 0.015).paint(orange)
var fox = torso.add(face, 0.1).add(leg.symmetric().paint(orange), 0.05)  # soft seams
var mesh = fox.mesh()                                   # 96 cells across, creases darkened
ap.draw_material(mesh, ap.Material(ap.WHITE, 0, 0.7), position)
```

| | |
|---|---|
| `sphere(radius, center)`, `box(size, round, center)`, `ellipsoid(radii, center)`, `torus(radius, tube, center)`, `cylinder(radius, height, round, center)`, `cone(bottom, top, height, round, center)` | solids, with rounded edges where they have edges |
| `capsule(from, to, radius, end_radius)` | a rod with round ends, tapered when the radii differ: limbs, fingers, necks, horns, branches |
| `tube(points, radii, smooth)` | a tube along a curve through points: tails, tentacles, trunks, cables |
| `lathe(outline, wall)` | an outline of (radius, height) spun around y: a solid (bottles, chess pieces, mushrooms), or a skin `wall` thick (vases, bowls, bells) |
| `extrude(outline, depth, round)` | an outline in x and y pushed along z, rounded: blades, signs, gears, roofs |
| `join(shapes, smooth)`, `empty()` | many shapes at once, and nothing (to build on in a loop) |
| `add(other, smooth)`, `cut(other, smooth)`, `overlap(other, smooth)` | join, carve, intersect; `smooth` is how far the seam blends, in units |
| `move(by)`, `turn(degrees)`, `scale(factor)` | place it (turns and scales are about the shape's origin) |
| `mirror(x, y, z)`, `symmetric(smooth)` | fold onto both sides; `symmetric` reflects a copy across x and swaps the copy's bones from `_l` to `_r` |
| `twist(degrees)`, `bend(degrees)`, `grow(by)`, `hollow(thickness)` | degrees a unit; grow outward (rounding everything); a skin |
| `displace(amount, size, kind, seed)` | noise in the surface: `"smooth"` (rocks, dough, terrain), `"ridged"` (bark, wrinkles), `"lumps"` (cobbles, warts, foliage), `"grain"` |
| `paint(color)`, `pattern(color, kind, size, amount, softness, axis)`, `fade(color, from, to, axis)` | colors: patterns are `"blotches"`, `"spots"`, `"stripes"`, `"speckles"`; a fade runs along an axis (bellies, socks, moss, tips) |
| `bone(name)` | which bone of a rig a part follows (see below) |
| `mesh(detail, occlusion, wear, wear_color)` | the mesh: `detail` cells across its longest side, creases darkened by `occlusion`, sharp edges worn toward a color by `wear` |
| `distance(point)`, `color_at(point)`, `hit(origin, direction)`, `low()`, `high()` | questions about it: collisions, and placing eyes, buttons, and rivets right on the surface |

Meshes have their painted colors in their vertices (a material's color multiplies them, so use
white to show them as painted). A feature narrower than two cells disappears and colors blur
over a cell or two, so mesh small, sharp things (eyes, buttons, trim) as a separate shape:
their own `detail` is then relative to their own size. Meshing takes a fraction of a second at
the default detail; make meshes once, before the game loop.

`noise(point, seed)`, `fbm(point, octaves, seed)`, and `cells(point, seed)` are the same
noise for your own use (terrain heights, scattering things, wobble).

### Surfaces

`surface(kind, color, second, accent, tiles, bump, roughness, seed, size)` paints a
procedural material in code: tileable color, relief (a normal map), and roughness. Its kinds
are `"stone"`, `"wood"`, `"metal"`, `"rust"`, `"fabric"`, `"leather"`, `"skin"`, `"scales"`,
`"bark"`, `"brick"`, `"tiles"`, `"ground"`, `"plaster"`, `"marble"`, `"sand"`, `"plastic"`,
and `"fur"`, each with colors of its own unless given. A surface wraps around whatever it draws
by position (triplanar mapping, which `Material.triplanar(tiles)` turns on for any material),
so sculpted meshes, which have no texture coordinates, need nothing more; `tiles` is how many
times the pattern repeats in a unit.

```flywheel
var rock = s.sphere(0.6).displace(0.15, 0.5).displace(0.03, 0.12, "ridged")
var boulder = rock.paint(ap.hex("#9a968c")).mesh(80, 0.7, 0.5)    # worn edges
var stone = ap.surface("stone", ap.WHITE)        # white: the painted color shows through
ap.draw_material(boulder, stone, position)
ap.draw_material(ap.plane(40, 40), ap.surface("ground"), vector3())
```

### Skinned characters

`rig.skin(shape, material, detail, blend)` dresses a rig in one sculpted body that bends at
every joint like a character from a modelling program, with no seams or gaps. Sculpt the body
around the rig's rest pose and tag each part with its bone; parts blend into their
neighbors' bones over `blend` units. Keep limbs clear of the body at rest (a cell or more
apart), or they are meshed as one and pull at each other when they move. A rig can have
several skins (the body, and the hair or eyes in finer detail) alongside its parts, and bones
added afterwards (a ponytail) still draw.

```flywheel
var rig = ap.Rig()
rig.bone("body", "", <vector3 0 0.5 0>)
rig.bone("tail", "body", <vector3 0 0 -0.3>)
rig.find("tail").tip = <vector3 0 0.1 -0.3>
var body = s.ellipsoid(<vector3 0.2 0.18 0.3>, <vector3 0 0.5 0>).bone("body")
var tail = s.tube([<vector3 0 0.5 -0.25>, <vector3 0 0.55 -0.5>, <vector3 0 0.65 -0.75>], [0.06, 0.05, 0.02]).bone("tail")
rig.skin(body.add(tail, 0.06).paint(ap.hex("#7a9a5a")), ap.Material(ap.WHITE, 0, 0.6))
rig.dangle(["tail"], 0.3)
```

`humanoid()` is sculpted this way now: a body, face, and hair skinned to its bones, so the
ready-made person bends at the shoulders, elbows, hips, and knees in one piece. Pass
`sculpted` false for the earlier figure built from parts.

### Walking

A `Gait` walks any rig with two-bone legs, procedurally: each foot stays planted where it
landed while the body moves on, then swings ahead in an arc to land half a step in front, the
groups of legs taking turns on one rhythm that quickens with speed (left and right; diagonal
pairs for four legs; triangles for six). The body bobs with each step, sinks as the legs
spread, and leans into speeding up and slowing down; arms swing with the opposite legs.
Standing still, the feet step back under the body, and turning on the spot they shuffle
round. Nothing slides, at any speed, and with `ground` set to a collision `World` the feet
find stairs and slopes.

```flywheel
var gait = ap.Gait(hero, "hips")
gait.leg("thigh_l", "shin_l", "foot_l", 0)
gait.leg("thigh_r", "shin_r", "foot_r", 1)
gait.arm("upper_arm_l", "foot_r")
gait.arm("upper_arm_r", "foot_l")
gait.ground = level

while ap.frame() do
    ...
    hero.place(position, heading)
    idle.sample(hero, ap.time())       # breathing and the upper body; the gait does the legs
    gait.update(velocity)
    for foot in gait.stepped() do
        ap.play_at(footstep, hero.position(foot))
    end
    hero.simulate()
    ap.scene_3d(camera, function() hero.draw() end, 20)
end
```

| `Gait` | |
|---|---|
| `Gait(rig, body)`, `leg(upper, lower, foot, group)`, `arm(bone, with_foot, degrees)` | the legs (groups step in turn) and arms |
| `update(velocity, dt)`, `stepped()`, `stepping()`, `reset()` | each frame after posing; the feet that landed; after a teleport |
| `stride`, `slowest`, `quickest`, `lift`, `bob`, `lean`, `speed_lean`, `ground` | the longest step, the slowest and quickest cycle (seconds), the feet's lift, the body's bob and lean, the ground |

For keyframed clips, `clip.overlap(["spine", "chest", "neck", "head"], 0.04)` delays each
bone of a chain after the one before, so motion ripples outward (follow-through) instead of
every joint moving at once.

### Looking at what you made

`turntable(path, scene, center, radius, views, size)` saves pictures of something from the
front, at three-quarters, from each side, the back, and above, in one image, using the lights
and sky in effect. Write a model, look at the picture, fix what looks wrong, and look again;
it runs unattended too (`SDL_VIDEODRIVER=offscreen`). For motion, draw a few frames of a
moving rig into a `Canvas` side by side and save it with `screenshot` (a filmstrip).

```flywheel
ap.turntable("fox.png", function()
    fox.draw()
end, <vector3 0 0.4 0>, 0.6)
```

### Modelling in code: a guide

Whoever writes the model (you, or an AI agent writing it for you), these habits are what
separate a model that looks made from one that looks like stacked primitives:

- **Silhouette first.** Block the big masses with ellipsoids and tapered capsules, and check
  the outline from the front and side in a turntable before adding any detail. Most of what
  makes a creature read is its proportions: head size, leg length, where the mass sits.
- **No hard seams.** Join parts with `add(other, smooth)`: a few hundredths of the parts' size
  for a crease-free seam, a third of their size to melt them together. Round box edges
  (`round`), and let nothing meet at a sharp right angle unless it is meant to be machined.
- **Taper.** Real limbs, horns, tails, and branches thin toward their ends: give `capsule` and
  `tube` two radii.
- **Three levels of detail.** Big forms, then medium ones (a muzzle, cheeks, a calf, a
  shoulder), then small ones (eyes, nostrils, brows, buttons, rivets) placed with `hit()`.
  Stop when the next level would not show at the distance the game shows it.
- **Break the perfection.** A little `displace` on rocks, bark, and foliage; patterns and
  `fade`s on creatures (pale bellies, dark socks, tail tips); `wear` on props; slightly
  different sizes and turns for repeated things.
- **Paint in shapes, texture in surfaces.** Paint gives the large color areas; a `surface()`
  over a white material gives the fine grain, so a few procedural materials cover many models.
- **Mesh small, sharp features apart.** Eyes and trim as their own skin or mesh stay crisp.
- **Animate with the tools, not by hand.** A `Gait` for walking, `dangle` for tails, ears,
  and hair, `look_at` for heads, springs for leaning and bobbing, `overlap` on clips, and
  `humanoid_moves()` as a start: hand-keyed angles are what make motion look stiff.
- **Look, then fix.** Render a turntable (and a filmstrip for motion) after every change of
  substance, and compare it with what the model is meant to be.

## Visual effects

Fire, smoke, explosions, magic, weather, sword trails, and lightning, all made in code: no
textures to paint, no effect editor. Its parts:

- An `Emitter` sends out particles and moves them along. Its settings are chained calls, and
  each one returns the emitter.
- A `Vfx` puts emitters together, with timing, a light, and a shake.
- `ap.vfx` plays effects and holds ready-made ones you can take apart.
- A `Trail` is a ribbon behind something moving.
- `Lightning` strikes between two points.

Particles are simulated in native code: thousands per frame cost little. The renderer gives
them depth:

- they glow into bloom
- soft particles melt into the ground instead of cutting through it
- smoke is lit by the sun, the sky, and nearby lights
- heat haze bends what is behind it

```flywheel
var fire = ap.vfx.campfire()                    # flames, embers, smoke, and a flickering light
fire.place(<vector3 0 0 0>)
fire.warm(2)                                    # already burning when the scene starts

# an emitter of your own: sparks pouring over a rim
var sparks = ap.Emitter("spark").ring(0.45).rate(90).life(0.8, 1.4)
sparks = sparks.direction(<vector3 0 1 0>, 50).speed(0.6, 1.4).falls(6).floor(0, 0.25)
sparks = sparks.size(0.02, 0.035).stretch(0.05).brightness(6)
sparks = sparks.colors([ap.Color(255, 250, 220), ap.Color(120, 220, 255), ap.Color(60, 120, 255, 0)], [0, 0.3, 1])
sparks.place(<vector3 4 1.1 4>)

while ap.frame() do
    if ap.mouse_pressed(ap.MOUSE_LEFT) do
        ap.vfx.play(ap.vfx.explosion(), target)  # plays, then frees itself
    end
    ap.vfx.update()
    fire.update()
    sparks.update()
    ap.clear(ap.SKY)
    ap.scene_3d(camera, function()
        draw_world()
        fire.draw()                             # effects after the solid things
        sparks.draw()
        ap.vfx.draw()
    end)
end
```

### Emitters

`ap.Emitter(sprite)` starts with one of the built-in sprites, drawn in code at start:

| Sprite | What it is |
| --- | --- |
| `glow`, `dot` | a soft light and a small round dot |
| `spark`, `flare`, `star` | a sharp streak of light, a four-pointed lens flare, and a star |
| `smoke`, `fire` | puffs and flames: 16-frame flipbooks that animate over each particle's life |
| `cloud` | a soft billow |
| `ring` | a thin circle (for shockwaves) |
| `shard`, `flake`, `drop`, `bubble` | debris, snow, water, and bubbles |
| `rune` | a magic circle |
| `trail`, `slash` | ribbons for trails and a blade's sweep |
| `pixel` | one hard square |

Each call below sets one thing about the emitter and returns it.

**Where particles start:**

- `point()`
- `sphere(radius, surface)`
- `ellipsoid(radii)`
- `hemisphere(radius)`
- `box(size, surface)`
- `disc(radius, edge, thickness)`
- `ring(radius)`
- `line(length)`

**How many:**

- `rate(per_second, per_unit)`: per_unit emits for each unit the emitter moves, which fills
  a fast emitter's path evenly.
- `emit(n)`: a burst.
- `emit_at(point, n)`
- `limit(count)`
- `life(min, max)`

**How they move:**

- `speed(min, max)`
- `direction(way, spread)` and `spread(degrees)`
- `outward()`: away from the emitter's center.
- `inherit(amount)`: takes on the emitter's own motion.
- `gravity(pull)`, `falls(9.8)` and `rises(1)`
- `drag(amount)`
- `turbulence(strength, size, change)`: curl noise, so particles swirl without bunching.
- `swirl(strength, pull)`: around the emitter's up axis.
- `local()`: particles move with the emitter.

**What they hit:**

- `floor(y, bounce, friction, die)`
- `collide(world, bounce, friction, die)`: any collision `World`.
- `on_death(emitter, n)`: starts n particles of another emitter where each particle ends.
- `on_hit(emitter, n)`: the same, where each particle hits something. Use these for
  fireworks, splashes, and dust from debris.

**How they look:**

- `colors(colors, times, brightness)`: a gradient over each particle's life.
- `variety(...)`: a second gradient; each particle mixes the two by a random amount.
- `brightness(amount)`: above 1 blooms.
- `sizes(curve, times)`
- `size(min, max)`
- `aspect(ratio)`
- `spin(min, max)`
- `jitter(amount)`: a flicker.
- `glow(1)`: adds its light to what is behind it.
- `lit(1)`: shaded by the sun, the sky, and lights, like smoke and dust.
- `soft(distance)`
- `distort(strength)`: bends the view behind it.
- `facing(way)`: `camera`, `velocity`, `ground`, `upright` (turns only about the vertical),
  or `emitter` (lies in the emitter's plane).
- `stretch(amount)`: long along its motion, like sparks and rain.
- `trail(points, seconds, width)`: a ribbon behind each particle.
- `texture(image, columns, rows, frames)` and `frames(mode, rate)`: a flipbook of your own,
  over its `life`, `random`, or `loop`.
- `mesh(mesh, material)`: 3D particles such as rocks, leaves, and coins.

**Placing and running:**

- `place(position, up)`: rotates the emitter so its +y points up.
- `place_matrix(m)`: attaches it to a bone or a moving thing.
- `teleport(...)`: moves it without leaving particles along the way.
- `update(dt)`
- `draw()` inside `begin_3d`
- `count()`
- `particle(i)`: a particle's position.
- `clear()`
- `spawning = false`: stops emitting and lets the particles already out finish.
- `scaled(factor)`: grows or shrinks every distance, speed, and size.

### Effects

A `Vfx` plays emitters together: `add(emitter, delay, duration, burst, offset)` starts each
one after `delay` seconds, emits for `duration` (or until `stop()`) and bursts `burst` at once,
`offset` from where the effect is placed. `light(color, range, strength, flicker, duration)`
lights the scene from inside it, and `shake(strength, ticks)` shakes the camera when it starts.

```flywheel
var hit = ap.Vfx("hit")
hit.add(ap.Emitter("flare").point().speed(0).life(0.12).size(1.2).brightness(8), 0, 0, 1)
var sparks = ap.Emitter("spark").sphere(0.05).outward().speed(4, 9).life(0.2, 0.5).falls(9)
hit.add(sparks.size(0.03).stretch(0.04).brightness(5), 0, 0, 30)
hit.light(ap.Color(255, 200, 140), 4, 2, 0, 0.15)
ap.vfx.play(hit, point, normal)                     # facing out of the surface it hit
```

Its methods:

- `place(position, up)`
- `update(dt)`
- `draw()`
- `restart()`
- `stop()`: emitting ends and what is in the air finishes.
- `finished()`
- `warm(seconds)`
- `ground(y)`: where floors are. By default a floor is level with where the effect plays.
- `free()`

`ap.vfx.play(effect, position, up)` plays an effect, updates and draws it with everything else
`ap.vfx` plays, and frees it when it has finished.

The ready-made effects take a size (or a width) and colors:

- `fire`, `smoke`, `campfire`, `torch`, `embers_area`
- `explosion`, `sparks`, `muzzle_flash`, `shockwave`, `dust`, `splash`
- `magic`, `portal`, `heal`, `teleport`, `poison`
- `firework`
- `rain`, `snow`, `fireflies`, `motes`

Each is a `Vfx` you can change after it is made: `emitters()` gives its parts.

Effects light the scene with point lights 4 to 7 (`ap.vfx.light_slots`). When more effects
want a light than there are, the brightest and briefest win, so a flash lights the scene even
in a room full of torches.

### Trails and lightning

`ap.Trail(life, width)` follows a point you `add()` each frame, or a blade's base and tip with
`add_blade()`. It draws a smoothed ribbon that fades over `life` seconds; draw it with
`draw()` or `draw_blade()`. You can set its `colors()`, `taper`, `glow`, and `brightness`.
`ap.vfx.slash(color)` and `ap.vfx.streak(color)` are trails ready for swords and bullets.

`ap.Lightning(from, to)` makes a branching bolt that flickers, lights its surroundings, and
dies away:

- `strike(seconds)`
- `update()`
- `draw()`
- its `color`, `width`, `jag`, `branches`, and `brightness`

For a single bolt drawn now, use `ap.vfx.bolt(from, to, ...)`.

### Effects in 2D

The same effects work in 2D games:

- `flat(pixels)` on an emitter or a `Vfx` makes one unit that many pixels.
- `place_2d(point, degrees)` places it on the screen, with up turned by `degrees`.
- `draw_2d()` draws it.
- `ap.vfx.play_2d(effect, point)` plays one.

`ap.vfx.explosion().flat(40)` is an explosion about 100 pixels across.

### Making effects that look good

- **Layer it.** A good effect is several emitters, each simple:
  - a flash that lasts a few frames
  - a hot core
  - sparks or debris that fly far
  - smoke or dust that lingers
  - a light
  - for impacts, a ring on the ground and a shake
- **Shape it in time.** Most of an effect's energy should be in its first tenth of a second,
  with a long, slow tail. Fast in, slow out: sizes that grow quickly then ease, and colors
  that start white-hot and cool to their hue.
- **Vary everything.** Use ranges for life, speed, size, and spin. `variety()` gives a second
  palette, and turbulence keeps motion from looking straight.
- **Brightness above 1** goes into bloom with the effects on. Fire, magic, and sparks should
  bloom. Smoke, dust, and water should not: make them `lit()` instead, so the scene's light
  falls on them.
- **Soft particles and fades.** Keep `soft()` on things that touch the ground. Fade alpha in
  and out with the color keys, never pop.
- **Fewer, larger particles** read better than many tiny ones for smoke and fire. Many tiny
  ones are right for sparks and embers.

## Collision

A `World` holds solid, unmoving geometry: boxes, meshes, models, and loose triangles, in a
bounding volume hierarchy, so tests stay cheap however big the level is. A `Body` walks
through it.

```flywheel
var level = ap.World()
var chapel = ap.load_model("chapel.glb")
level.add_model(chapel)                                       # every triangle, as drawn
level.add_box(<vector3 -20 -1 -20>, <vector3 20 0 20>)      # a floor
var door = level.add_box(<vector3 2 0 -0.1>, <vector3 3 2.2 0.1>)

var player = ap.Body(vector3())                        # feet at the origin
while ap.frame() do
    while ap.tick(60) do
        var wish = ...                                        # from input, along the ground
        player.velocity = vector3(wish.x * 6, player.velocity.y, wish.z * 6)
        if player.grounded and jumped do
            player.velocity.y = 7
        end
        player.update(level)                                  # gravity, then move and slide
    end
    ...
end
```

| `World` | |
|---|---|
| `add_box(low, high, group)`, `add_cube(center, size, rotation, group)` | boxes along the axes, or turned |
| `add_mesh(mesh, position, rotation, size, group)`, `add_model(model, position, rotation, size, group)` | triangles placed as `draw` and `draw_model` place them (a model in its current pose) |
| `add_triangles(points, group)` | three `vector3` per triangle |
| `group()`, `enable(group, on)`, `remove(group)`, `clear()`, `triangles()` | each add makes a group unless given one; switch a group off (an open door) or take it out |
| `raycast(ray, reach)` | a `Hit`: `found`, `distance`, `point`, `normal` (facing the ray), `group` |
| `sees(from, to)`, `overlaps(center, radius)` | line of sight; whether a sphere touches anything |
| `sweep(from, to, radius)` | how far (0 to 1) a sphere gets before touching: keeps a following camera out of walls |
| `draw(color)`, `draw_debug(color)` | the triangles' edges (`draw_debug` only while debug drawing is on) |

A `Body` is an upright capsule standing on `position`: `radius` (0.35) wide and `height` (1.8)
tall. `move(world, motion)` slides it along walls, lets it stand still on slopes up to `slope`
degrees (50) instead of sliding down, climbs stairs and ledges up to `step` (0.3) high
smoothly, and keeps it on the ground going down slopes and stairs up to `snap` (0.3) below
instead of launching off them; it does none of that while jumping (moving up). After a move,
`grounded`, `ground_normal`, `ground_group`, `hit_wall`, `wall_normal`, and `hit_ceiling` say
what it touched. `update(world, gravity = 20)` adds gravity to `velocity`, moves by it for
`delta()`, and takes out what went into the ground, a ceiling, or a wall. `center()` and
`top()` give points on it, `overlaps(other)` tests two bodies, and `push_apart(world, other,
this_one_stays)` separates them side to side without pushing either into a wall, so fighters
and crowds cannot walk through each other.

Boxes and triangles need no window, so a game server can build the same `World` as the
players. Meshes and models are read back from the graphics card when added; a skinned model
collides in its bind pose. Worlds are freed when no longer referenced, or by `free()`.

### Pathfinding

A `NavGrid` maps where a walker fits in a World, and finds paths through it: around walls,
up stairs and ramps, onto platforms, under and over bridges. Building one takes a few tens of
milliseconds for a large level; a path takes well under a millisecond.

```flywheel
var nav = ap.NavGrid(level, <vector3 -30 -1 -30>, <vector3 30 10 30>)   # the level's box
var follow = ap.PathFollower(nav)

while ap.frame() do
    var way = follow.direction(enemy.position, player.position)   # re-plans as the player moves
    enemy.velocity = vector3(way.x * 3.5, enemy.velocity.y, way.z * 3.5)
    enemy.update(level)
end
```

| | |
|---|---|
| `NavGrid(world, low, high, cell = 0.5, radius = 0.4, height = 1.8, step = 0.35, slope = 45)` | cells `cell` square over the box; a walker is a capsule `radius` wide and `height` tall that steps up `step` and stands on slopes up to `slope` degrees. Every floor in a cell counts, so stacked floors work |
| `find(from, to, smooth = true, partial = true)` | a `Path`: `points` from start to goal, `found()` whether it gets there, `length()`, `draw(color)`. Smooth paths turn only at corners. With `partial`, an unreachable goal gives the way to the nearest point that can be reached |
| `walkable(point)`, `nearest(point, within)` | whether a walker can stand there; the nearest place to stand |
| `cost(low, high, cost)`, `block(low, high)` | make floors in a box costlier (paths go around mud and fire unless the way around is longer) or cheaper (roads), or close them (a locked door) |
| `rebuild()`, `count()` | build it again after the World changes (`enable` a door's group off, then `rebuild`); how many places it holds |
| `draw(color, links)`, `draw_debug` | crosses on every place to stand (red blocked, orange costly), or the links between them |
| `PathFollower(nav)`: `direction(position, goal, dt)`, `arrived(position)`, `reset()`, `draw()` | walks toward a goal that moves: a flat direction to head (zero once there), a new path every `repath` seconds or when the goal moves more than `moved` units; `reach` and `arrive` say how close counts |

Navigation needs no window, so a game server can find paths too.

## Sound

```flywheel
var jump = ap.load_sound("jump.wav")
var blip = ap.tone(ap.WAVE_SQUARE, 880, 0.1)             # no file needed
var voice = jump.play(0.8, 1.2)                          # volume, pitch
var music = ap.load_sound("theme.wav").loop(0.5)
ap.stop(music)
```

`tone(wave, frequency, seconds, slide_to, volume)` synthesizes effects (`WAVE_SINE`,
`WAVE_SQUARE`, `WAVE_SAW`, `WAVE_TRIANGLE`, `WAVE_NOISE`). Up to 32 sounds play at once;
`set_volume`, `set_pitch`, `pause`, `playing`, `stop_all`, and `master_volume` control them.
Sound files are WAV or Ogg Vorbis (`.ogg`).

Music streams from its file instead of loading whole: an Ogg track is decoded a little at a
time on the audio thread, so a long track costs almost no memory and keeps playing while a
frame takes long.

```flywheel
ap.play_music("theme.ogg", 0.6)            # volume; loops unless you pass false
ap.music_volume(0.3)
ap.pause_music()
ap.pause_music(false)
print ap.music_position(), ap.music_length()
ap.seek_music(30)
ap.stop_music()
```

One track plays at a time; `play_music` replaces it. `music_playing()` turns false after a
track that does not loop ends.

### Sound in space

`play_at` and `loop_at` put a sound at a point, heard from a listener: louder in the ear on
its side (never only one ear), quieter and muffled behind so front and back can be told
apart, full volume within `near` and falling off with distance beyond it, and silent from
`far` on (0, the default, is never silent).

```flywheel
var step = ap.load_sound("footstep.ogg")
var fire = ap.load_sound("fire.ogg").loop_at(<vector3 4 0 -2>, 0.8, 1, 2, 40)   # volume, pitch, near, far
while ap.frame() do
    ap.listen_from(camera)                     # or ap.listener(head, facing)
    ap.move_voice(fire, torch.position)        # it follows what makes it
    if landed do
        step.play_at(enemy.position)
    end
end
```

The listener can move and turn each frame and every sound follows at once, gliding over about
10 ms so nothing clicks. Stereo files are mixed to mono to be placed. `ears(voice)` tells how
a voice is heard (x and y the ear gains, z how muffled, 0 in front to 1 behind), and
`in_cone(origin, forward, point, degrees)` whether a point is within a cone of view (along
the ground unless `flat` is false), for checks such as "is the player facing the sound".
`set_volume`, `set_pitch`, `pause`, and `stop` work on voices in space too.

## Frame data

Hitboxes, hurtboxes, cancel windows, and other per-frame facts of a move live in a TOML (or
JSON) file next to the game, or in a glTF model's animations. Frames count from 1, one per
tick.

```toml
[jab]
frames = 18
damage = 30                                    # any number: move.value("damage")
hitbox = [{ from = 5, to = 7, box = [20, -60, 40, 20], hitstun = 12, hitstop = 6 }]
hurtbox = [{ from = 1, to = 18, box = [-20, -90, 40, 90] }]
cancel = [{ from = 6, to = 12, into = ["special"] }]
invincible = [1, 3]                            # a named window: first and last frame
markers = { sound = 5, step = [3, 9] }
```

```flywheel
var data = ap.load_frames("fighter.frames.toml")
var jab = data.move("jab")
if jab.active(frame) do ... end                          # a hitbox is out
for hit in jab.hitboxes(frame) do
    if hit.placed(me.position, me.facing).overlaps(target) do
        ap.hitstop(int(hit.value("hitstop", 6)))
    end
end
jab.can_cancel(frame, "special"); jab.in_window("invincible", frame); jab.at("sound", frame)
jab.draw_debug(frame, me.position, me.facing)            # boxes, when debug drawing is on
```

Boxes are x, y, width, height from the character's origin for a character facing right;
`placed(origin, facing)` puts one in the world, mirrored for facing left. Any list of tables
with a `box` is a box of that kind (`pushbox`, `throwbox`, ...), and the numbers given with a
box are its `value`s. A `Move` also has `boxes_at(frame, kind)`, `startup()`, `marker(name)`,
`next(frame)` and `done(frame)` (for looping and one-shot moves), and `seconds(frame)` for
syncing an animation.

The file is watched while the game runs: save it and the moves change on the next frame, in
place (a `Move` you hold sees the new numbers). A file with a mistake prints the error and
keeps the last good data.

`model.frame_data()` reads the same tables from a glTF model's animation `extras` (in Blender:
custom properties on the action, exported with Include > Custom Properties), one move per
animation, named after it.

## Debug drawing

`debug(on)` turns debug drawing on, and F1 toggles it during play (`debug_toggle_key` changes
the key). While it is on, `Move.draw_debug` shows boxes (hitboxes red, hurtboxes blue, others
green) with the move's frame number, `debug_rect`, `debug_point`, and `debug_line_3d` draw,
and a panel in the corner shows the frame rate, frame and tick numbers, hitstop, every
`debug_text(line)` of the frame, and input displays from `debug_inputs(label, inputs)`. When
it is off, all of these do nothing.

## Helpers

`lerp`, `approach`, `remap`, `smooth`, `ease_in`, `ease_out`, `pulse(period)`; `random(low,
high)`, `chance(probability)`, `random_in(rect)`, `random_direction()`; `circles_overlap`,
`circle_overlaps_rect`; `Timer(interval)` with `tick()`; and `Particles()` with `burst`,
`update`, and `draw`.

## Examples

```sh
flywheel examples/hello.fw        # a window, input, text
flywheel examples/sparkwell.fw    # a small arcade game
flywheel examples/platformer.fw   # a tile map, jumps with coyote time, a following camera
flywheel examples/shooter.fw      # a top-down shooter: waves, aiming, many bullets
flywheel examples/gallery.fw      # a lit 3D scene with picking
flywheel examples/showroom.fw     # shadows, materials, a forest of instances; add -- model.glb
flywheel examples/skyhop.fw       # a 3D platformer: islands, moving platforms, crystals to find
flywheel --hot examples/fighter.fw   # a fighting-game training stage: ticks, motions, frame data
flywheel examples/crypt.fw        # walking a 3D room with stairs and slopes; a sound to turn toward
flywheel examples/beta-6-shaders.fw     # a block world with sky, sun rays, light shafts, water, swaying trees
flywheel examples/beta-6-animation.fw   # a character made in code: blended moves, IK, a flowing cape, hair
flywheel examples/beta-6-animator.fw    # an animation editor: pose, key, ease, mirror, and save clips
flywheel examples/beta-9-sculpting.fw   # a meadow sculpted in code: a walking person and fox, props, surfaces
flywheel examples/beta-10-vfx.fw        # a shrine full of effects: fire, a portal, magic, weather, explosions
```

The Vernier package (`pulley add polymorphia.vernier`) has its own examples of what passes can do:
`beta-7-vernier-world.fw` (a block world through every look), `beta-7-vernier-gallery.fw`
(focus and styles on one object at a time), and `beta-7-vernier-shooter.fw` (a pixelated
first-person shooter).

```sh
```

`flywheel --new --game NAME` (or `pulley new NAME --game`) starts a project with Aperture as a
dependency and a small playable game.

To run a game unattended (tests, CI, thumbnails), `APERTURE_FRAMES=n` ends it after n frames
and `APERTURE_SCREENSHOT=path` saves the last one. Every frame of such a run counts as exactly
1/`target_fps` (or 1/60) seconds, however fast it really draws, so the run is the same every
time:

```sh
SDL_VIDEODRIVER=offscreen APERTURE_FRAMES=120 APERTURE_SCREENSHOT=shot.png flywheel game.fw
```

## Tests

```sh
flywheel --test tests/
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy flywheel --test tests/    # with no display
```

The tests open a hidden window, draw, and read the pixels back. `tests/models/` holds small
glTF, GLB, and OBJ files written by `tools/test_models.py`, and `tests/audio/beep.ogg` is half
a second of a 440 Hz tone.

## Notes

- One window at a time; drawing calls belong to the thread that opened it.
- A file in your project named like a module Aperture imports (`math.fw`, `gc.fw`, `fs.fw`,
  `json.fw`, `toml.fw`, `hot.fw`) takes its place, as for any Flywheel import; rename the file.
- `native/backend.c` is the renderer (with the particle simulation and the sprites drawn in
  code for visual effects); `native/model.h` reads glTF and OBJ models;
  `native/sculpt.h` evaluates and meshes shapes, makes noise, and paints surfaces;
  `native/stb_image.h` (v2.32, public domain) decodes images; `native/stb_vorbis.h`
  (stb_vorbis v1.24, public domain) decodes Ogg Vorbis; `native/font5x7.h` is generated
  by `tools/font.py`.
