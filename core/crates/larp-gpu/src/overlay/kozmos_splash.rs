// Kozmos Cekirdek: Kozmos retro CRT boot splash & click-to-continue overlay.
//! Draws the CRT pixel-art KOZMOS emblem centered on the `#20202C` account
//! picker screen (`11 draws/frame`) along with an animated pixel click prompt,
//! skipping the earlier `1..=2 draws/frame` black boot screen. Dismisses
//! permanently when the user clicks / presses Space / Enter or enters world.

use std::sync::{Mutex, OnceLock};
use std::sync::atomic::{AtomicU32, AtomicU64, AtomicU8, Ordering};
use std::time::Instant;

use windows::Win32::Graphics::Direct3D12::*;
use windows::Win32::Graphics::Dxgi::Common::*;

use super::{Picture, Texel, encode_with_white, font};

const SPLASH_RLE: &[u8] = include_bytes!("kozmos_boot_splash.rle");
const MATTE: [u8; 3] = [32, 32, 44]; // #20202C exact screen match
const STATE_WAITING: u8 = 0;
const STATE_SHOWING: u8 = 1;
const STATE_DISMISSED: u8 = 2;

const PICKER_MIN_DRAWS: u32 = 6;
const PICKER_MAX_DRAWS: u32 = 24;
const PICKER_STREAK_TO_SHOW: u32 = 4;
const WAITING_WORLD_DRAWS: u32 = 45;
const LEAVE_PICKER_DRAWS: u32 = 28;
const WORLD_FRAMES_TO_HIDE: u32 = 3;
const INPUT_DEBOUNCE_FRAMES: u64 = 10;

const PHASES: usize = 12;
const PHASE_MS: u128 = 85;
const PROMPT_TEXT: &str = "EKRANA TIKLA  *  SPACE";
const EXTRA_H: u32 = 76;

static STATE: AtomicU8 = AtomicU8::new(STATE_WAITING);
static PICKER_STREAK: AtomicU32 = AtomicU32::new(0);
static WORLD_STREAK: AtomicU32 = AtomicU32::new(0);
static PRESENT_FRAMES: AtomicU64 = AtomicU64::new(0);
static SHOWN_AT_FRAME: AtomicU64 = AtomicU64::new(0);
static START_TIME: OnceLock<Instant> = OnceLock::new();

struct DecodedSplash {
    width: u32,
    height: u32,
    pixels: Vec<[u8; 4]>,
}

#[derive(Clone, Copy, PartialEq, Eq)]
struct OutputKey {
    format: DXGI_FORMAT,
    pq_white: Option<u32>,
    phase: usize,
    scale: u32,
}

struct Cached {
    key: OutputKey,
    buffer: ID3D12Resource,
    footprint: D3D12_PLACED_SUBRESOURCE_FOOTPRINT,
    width: u32,
    height: u32,
}

static CACHE: Mutex<Option<Cached>> = Mutex::new(None);
static DECODED: OnceLock<Option<DecodedSplash>> = OnceLock::new();

/// Whether the account-picker CRT splash overlay should currently be drawn.
pub fn active() -> bool {
    STATE.load(Ordering::Acquire) == STATE_SHOWING
}

/// Whether the splash has been showing long enough to accept a dismiss input
/// without being cleared by a stray click held across the boot transition.
pub fn can_dismiss_on_input() -> bool {
    active()
        && PRESENT_FRAMES.load(Ordering::Acquire)
            >= SHOWN_AT_FRAME.load(Ordering::Acquire).saturating_add(INPUT_DEBOUNCE_FRAMES)
}

/// Dismisses the startup splash permanently for this session.
pub fn dismiss() {
    STATE.store(STATE_DISMISSED, Ordering::Release);
}

fn advance_state(state: u8, frame_draws: u32, picker_streak: &mut u32, world_streak: &mut u32) -> u8 {
    match state {
        STATE_WAITING => {
            if (PICKER_MIN_DRAWS..=PICKER_MAX_DRAWS).contains(&frame_draws) {
                *world_streak = 0;
                *picker_streak = picker_streak.saturating_add(1);
                if *picker_streak >= PICKER_STREAK_TO_SHOW {
                    STATE_SHOWING
                } else {
                    STATE_WAITING
                }
            } else if frame_draws > WAITING_WORLD_DRAWS {
                *picker_streak = 0;
                *world_streak = world_streak.saturating_add(1);
                if *world_streak >= WORLD_FRAMES_TO_HIDE {
                    STATE_DISMISSED
                } else {
                    STATE_WAITING
                }
            } else {
                *picker_streak = 0;
                *world_streak = 0;
                STATE_WAITING
            }
        }
        STATE_SHOWING => {
            if frame_draws > LEAVE_PICKER_DRAWS {
                *world_streak = world_streak.saturating_add(1);
                if *world_streak >= WORLD_FRAMES_TO_HIDE {
                    STATE_DISMISSED
                } else {
                    STATE_SHOWING
                }
            } else {
                *world_streak = 0;
                STATE_SHOWING
            }
        }
        _ => STATE_DISMISSED,
    }
}

/// Called once per presented host frame with its scene draw count.
pub fn note_present(frame_draws: u32) {
    let frame_num = PRESENT_FRAMES.fetch_add(1, Ordering::Release) + 1;
    let cur = STATE.load(Ordering::Acquire);
    if cur == STATE_DISMISSED {
        return;
    }
    let mut ps = PICKER_STREAK.load(Ordering::Relaxed);
    let mut ws = WORLD_STREAK.load(Ordering::Relaxed);
    let next = advance_state(cur, frame_draws, &mut ps, &mut ws);
    PICKER_STREAK.store(ps, Ordering::Relaxed);
    WORLD_STREAK.store(ws, Ordering::Relaxed);
    if next != cur {
        if next == STATE_SHOWING {
            SHOWN_AT_FRAME.store(frame_num, Ordering::Release);
        }
        STATE.compare_exchange(cur, next, Ordering::AcqRel, Ordering::Acquire).ok();
    }
}

/// Drops any cached GPU upload buffer once the splash is permanently dismissed.
pub(super) fn clear_cache_if_dismissed() {
    if STATE.load(Ordering::Acquire) == STATE_DISMISSED {
        if let Ok(mut guard) = CACHE.try_lock() {
            *guard = None;
        }
    }
}

fn decode_rle(blob: &[u8]) -> Option<DecodedSplash> {
    if blob.len() < 8 || &blob[0..4] != b"KZBM" {
        return None;
    }
    let width = u32::from(u16::from_le_bytes([blob[4], blob[5]]));
    let height = u32::from(u16::from_le_bytes([blob[6], blob[7]]));
    let expected = usize::try_from(width.checked_mul(height)?).ok()?;
    let mut pixels = Vec::with_capacity(expected);
    let mut pos = 8usize;
    while pos < blob.len() {
        let tag = blob[pos];
        pos += 1;
        let count = usize::from(tag & 0x7F) + 1;
        if tag & 0x80 != 0 {
            if pos + 4 > blob.len() {
                return None;
            }
            let px = [blob[pos], blob[pos + 1], blob[pos + 2], blob[pos + 3]];
            pos += 4;
            for _ in 0..count {
                pixels.push(px);
            }
        } else {
            let need = count.checked_mul(4)?;
            if pos + need > blob.len() {
                return None;
            }
            for chunk in blob[pos..pos + need].chunks_exact(4) {
                pixels.push([chunk[0], chunk[1], chunk[2], chunk[3]]);
            }
            pos += need;
        }
    }
    (pixels.len() == expected).then_some(DecodedSplash { width, height, pixels })
}

fn decoded() -> Option<&'static DecodedSplash> {
    DECODED.get_or_init(|| decode_rle(SPLASH_RLE)).as_ref()
}

fn blend_rgb(bg: [u8; 3], fg: [u8; 3], alpha: u8) -> [u8; 3] {
    if alpha == 0 {
        return bg;
    }
    if alpha == 255 {
        return fg;
    }
    let a = u16::from(alpha);
    let inv = 255 - a;
    [
        ((u16::from(fg[0]) * a + u16::from(bg[0]) * inv + 127) / 255) as u8,
        ((u16::from(fg[1]) * a + u16::from(bg[1]) * inv + 127) / 255) as u8,
        ((u16::from(fg[2]) * a + u16::from(bg[2]) * inv + 127) / 255) as u8,
    ]
}

fn put_px(pixels: &mut [[u8; 3]], w: usize, h: usize, x: i32, y: i32, col: [u8; 3], alpha: u8) {
    if x < 0 || y < 0 || x >= w as i32 || y >= h as i32 {
        return;
    }
    let idx = y as usize * w + x as usize;
    pixels[idx] = blend_rgb(pixels[idx], col, alpha);
}

fn draw_ring(pixels: &mut [[u8; 3]], w: usize, h: usize, cx: i32, cy: i32, r: i32, col: [u8; 3], alpha: u8) {
    if r <= 0 || alpha == 0 {
        return;
    }
    let r_min = (r - 1).max(0) as f32;
    let r_max = (r as f32) + 1.0;
    for dy in -(r + 2)..=(r + 2) {
        for dx in -(r + 2)..=(r + 2) {
            let d = ((dx * dx + dy * dy) as f32).sqrt();
            if d >= r_min - 0.5 && d <= r_max + 0.5 {
                let dist = (d - r as f32).abs();
                let cov = (1.0 - (dist / 1.35)).clamp(0.0, 1.0);
                let a = (f32::from(alpha) * cov).round() as u8;
                put_px(pixels, w, h, cx + dx, cy + dy, col, a);
            }
        }
    }
}

fn render_phase(phase: usize) -> Option<Picture> {
    let logo = decoded()?;
    let w = logo.width as usize;
    let h = logo.height as usize + EXTRA_H as usize;
    let mut pixels = vec![MATTE; w * h];

    // 1. Alpha-composite centered retro CRT KOZMOS logo onto exact #20202C floor.
    for y in 0..logo.height as usize {
        for x in 0..w {
            let [r, g, b, a] = logo.pixels[y * w + x];
            if a != 0 {
                pixels[y * w + x] = blend_rgb(MATTE, [r, g, b], a);
            }
        }
    }

    // 2. Crisp warm champagne-gold divider beneath logo.
    let line_y = logo.height as usize + 8;
    let line_half = 88i32;
    let cx = (w / 2) as i32;
    for dx in -line_half..=line_half {
        let t = 1.0 - (dx.abs() as f32 / line_half as f32);
        let alpha = (t * 155.0).round() as u8;
        put_px(&mut pixels, w, h, cx + dx, line_y as i32, [229, 184, 105], alpha);
    }

    // 3. Draw `"EKRANA TIKLA  *  SPACE"` shifted slightly left of center so the animated cursor sits beside it cleanly.
    let char_count = PROMPT_TEXT.chars().count();
    let text_w = char_count * 12;
    let text_x0 = (w.saturating_sub(text_w + 46)) / 2;
    let text_y0 = logo.height as usize + 28;
    let pulse = ((phase as f32 / PHASES as f32) * std::f32::consts::TAU).sin() * 0.5 + 0.5;
    let text_col = [
        (194.0 + pulse * 50.0).round() as u8,
        (198.0 + pulse * 48.0).round() as u8,
        (212.0 + pulse * 40.0).round() as u8,
    ];
    for (ci, ch) in PROMPT_TEXT.chars().enumerate() {
        if ch == ' ' {
            continue;
        }
        let glyph = font::glyph(ch);
        let gx0 = text_x0 + ci * 12 + 1;
        for (gy, row) in glyph.iter().enumerate() {
            for (gx, &on) in row.iter().enumerate() {
                if on {
                    let px = gx0 + gx;
                    let py = text_y0 + gy;
                    if px < w && py < h {
                        pixels[py * w + px] = text_col;
                    }
                }
            }
        }
    }

    // 4. Animated retro pixel pointer + expanding champagne click ripple to the right of the prompt.
    let cursor_base_x = (text_x0 + text_w + 18) as i32;
    let cursor_base_y = text_y0 as i32 - 1;
    let click_dip = if (3..=5).contains(&phase) { 2 } else { 0 };
    let ripple_cx = cursor_base_x + 2;
    let ripple_cy = cursor_base_y + 2 + click_dip;
    if (4..=10).contains(&phase) {
        let p = (phase - 4) as i32;
        let rad = 4 + p * 2;
        let a = (210 - p * 28).max(20) as u8;
        draw_ring(&mut pixels, w, h, ripple_cx, ripple_cy, rad, [229, 184, 105], a);
    }

    const CURSOR: [&str; 11] = [
        "10000000",
        "11000000",
        "12100000",
        "12210000",
        "12221000",
        "12222100",
        "12211110",
        "12110000",
        "11011000",
        "00001100",
        "00001100",
    ];
    let scale_px = 2i32;
    for (ry, row) in CURSOR.iter().enumerate() {
        for (rx, b) in row.bytes().enumerate() {
            let col = match b {
                b'1' => Some([14, 16, 24]),
                b'2' => Some(if (3..=5).contains(&phase) { [229, 184, 105] } else { [248, 249, 252] }),
                _ => None,
            };
            if let Some(c) = col {
                for sy in 0..scale_px {
                    for sx in 0..scale_px {
                        put_px(
                            &mut pixels,
                            w,
                            h,
                            cursor_base_x + (rx as i32) * scale_px + sx,
                            cursor_base_y + click_dip + (ry as i32) * scale_px + sy,
                            c,
                            255,
                        );
                    }
                }
            }
        }
    }

    Some(Picture {
        width: w as u32,
        height: h as u32,
        pixels,
    })
}

fn upscale_integer(pic: Picture, scale: u32) -> Picture {
    if scale <= 1 {
        return pic;
    }
    let s = scale as usize;
    let sw = pic.width as usize;
    let sh = pic.height as usize;
    let dw = sw * s;
    let dh = sh * s;
    let mut pixels = vec![MATTE; dw * dh];
    for y in 0..sh {
        for x in 0..sw {
            let col = pic.pixels[y * sw + x];
            for sy in 0..s {
                let row = (y * s + sy) * dw;
                let col_start = x * s;
                pixels[row + col_start..row + col_start + s].fill(col);
            }
        }
    }
    Picture {
        width: dw as u32,
        height: dh as u32,
        pixels,
    }
}

/// Records a cached upload copy of the retro CRT KOZMOS boot splash into `back`.
pub(super) fn record(
    host: &crate::host::Host,
    list: &ID3D12GraphicsCommandList,
    back: &ID3D12Resource,
    format: DXGI_FORMAT,
    width: u32,
    height: u32,
    hdr_white: Option<f32>,
) -> Option<ID3D12Resource> {
    if !active() || width < 600 || height < 300 {
        return None;
    }
    let texel: Texel = super::copy::texel(format)?;
    let elapsed_ms = START_TIME.get_or_init(Instant::now).elapsed().as_millis();
    let phase = ((elapsed_ms / PHASE_MS) % PHASES as u128) as usize;
    let scale = if width >= 2500 && height >= 1400 { 2 } else { 1 };
    let pq_white = if format == DXGI_FORMAT_R10G10B10A2_UNORM {
        hdr_white.map(f32::to_bits)
    } else {
        None
    };
    let key = OutputKey {
        format,
        pq_white,
        phase,
        scale,
    };

    let mut guard = CACHE.lock().unwrap_or_else(|e| e.into_inner());
    let needs_upload = guard.as_ref().is_none_or(|c| c.key != key);
    if needs_upload {
        let base_pic = render_phase(phase)?;
        let pic = upscale_integer(base_pic, scale);
        let pitch = (u64::from(pic.width) * texel.bytes() as u64)
            .next_multiple_of(u64::from(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT));
        let (buffer, data) = host.upload_buffer(crate::hostmem::Pool::Upload, pitch * u64::from(pic.height))?;
        let footprint = D3D12_PLACED_SUBRESOURCE_FOOTPRINT {
            Offset: 0,
            Footprint: D3D12_SUBRESOURCE_FOOTPRINT {
                Format: format,
                Width: pic.width,
                Height: pic.height,
                Depth: 1,
                RowPitch: pitch as u32,
            },
        };
        // SAFETY: newly allocated upload buffer holds pitch * pic.height writable bytes.
        unsafe { encode_with_white(&pic, texel, data, pitch as usize, pq_white) };
        *guard = Some(Cached {
            key,
            buffer,
            footprint,
            width: pic.width,
            height: pic.height,
        });
    }

    let cached = guard.as_ref()?;
    if cached.width > width || cached.height > height {
        return None;
    }
    let x = (width - cached.width) / 2;
    let y = ((height - cached.height) * 46) / 100;
    let from = D3D12_TEXTURE_COPY_LOCATION {
        // SAFETY: borrowed COM pointer that lives inside cached.buffer until returned clone is retired.
        pResource: unsafe { std::mem::transmute_copy(&cached.buffer) },
        Type: D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
        Anonymous: D3D12_TEXTURE_COPY_LOCATION_0 {
            PlacedFootprint: cached.footprint,
        },
    };
    let to = D3D12_TEXTURE_COPY_LOCATION {
        // SAFETY: valid destination back-buffer resource in COPY_DEST state.
        pResource: unsafe { std::mem::transmute_copy(back) },
        Type: D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
        Anonymous: D3D12_TEXTURE_COPY_LOCATION_0 { SubresourceIndex: 0 },
    };
    // SAFETY: list is open, back is in COPY_DEST, and cached.buffer clone is kept alive by caller.
    unsafe { list.CopyTextureRegion(&to, x, y, 0, &from, None) };
    Some(cached.buffer.clone())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rle_decodes_cleanly() {
        let dec = decoded().expect("kozmos_boot_splash.rle must decode");
        assert_eq!(dec.width, 540);
        assert_eq!(dec.height, 160);
        assert_eq!(dec.pixels.len(), 540 * 160);
        assert_eq!(dec.pixels[0][3], 0, "top-left corner must be transparent");
        assert!(dec.pixels.iter().any(|p| p[3] > 200 && p[0] > 180), "logo must have bright phosphor pixels");
    }

    #[test]
    fn render_phase_all_frames_valid() {
        let f0 = render_phase(0).expect("phase 0");
        assert_eq!(f0.width, 540);
        assert_eq!(f0.height, 160 + EXTRA_H);
        assert_eq!(f0.pixels[0], MATTE);
        let mut saw_diff = false;
        for phase in 1..PHASES {
            let fx = render_phase(phase).expect("phase x");
            assert_eq!(fx.width, f0.width);
            assert_eq!(fx.height, f0.height);
            if fx.pixels != f0.pixels {
                saw_diff = true;
            }
        }
        assert!(saw_diff, "animated phases should update cursor / ripple pixels");
    }

    #[test]
    fn account_picker_only_state_machine() {
        let mut state = STATE_WAITING;
        let mut ps = 0u32;
        let mut ws = 0u32;

        // Early black boot screen (1..2 draws/frame for 500 frames) must stay WAITING (hidden).
        for i in 0..500 {
            let draws = if i < 250 { 1 } else { 2 };
            state = advance_state(state, draws, &mut ps, &mut ws);
            assert_eq!(state, STATE_WAITING);
        }

        // Entering HESAP SECICI (11 draws/frame) shows after 4 consecutive frames.
        for _ in 0..3 {
            state = advance_state(state, 11, &mut ps, &mut ws);
            assert_eq!(state, STATE_WAITING);
        }
        state = advance_state(state, 11, &mut ps, &mut ws);
        assert_eq!(state, STATE_SHOWING);

        // Stays SHOWING while on HESAP SECICI (11 draws) or brief 2-draw dip.
        state = advance_state(state, 11, &mut ps, &mut ws);
        assert_eq!(state, STATE_SHOWING);
        state = advance_state(state, 2, &mut ps, &mut ws);
        assert_eq!(state, STATE_SHOWING);

        // Transient single 120-draw spike doesn't kill it if interrupted; 3 consecutive >28 draws dismisses permanently.
        state = advance_state(state, 120, &mut ps, &mut ws);
        assert_eq!(state, STATE_SHOWING);
        state = advance_state(state, 11, &mut ps, &mut ws);
        assert_eq!(state, STATE_SHOWING);
        for _ in 0..2 {
            state = advance_state(state, 120, &mut ps, &mut ws);
            assert_eq!(state, STATE_SHOWING);
        }
        state = advance_state(state, 120, &mut ps, &mut ws);
        assert_eq!(state, STATE_DISMISSED);

        // Never re-enters SHOWING even if 11 draws/frame returns later in pause/loading.
        for _ in 0..10 {
            state = advance_state(state, 11, &mut ps, &mut ws);
            assert_eq!(state, STATE_DISMISSED);
        }
    }
}
