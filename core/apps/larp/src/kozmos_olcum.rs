// Kozmos Cekirdek: Kozmos tarafindan eklendi, 2026-12-16 (bkz. KOZMOS-DEGISIKLIKLER.md).
//! Kozmos olcum: islemci zamaninin nereye gittigini play.log'a yazar.
//!
//! Her `KOZMOS_OLCUM_SN` saniyede (varsayilan 5) bir kez bu surecin tum
//! is parcaciklarinin (thread) islemci zamanini okur ve iki satir yazar:
//! is parcaciklari adlarina gore gruplanmis toplamlar ve en yogun tekil is
//! parcaciklari. %100 = tam dolu bir mantiksal cekirdek. Oyunun kendi is
//! parcaciklari ile cekirdegin (ceviri, ses, yukleme) is parcaciklarini
//! ayirt edip hangisinin kareyi tuttugunu gormek icin.
//!
//! Maliyeti ihmal edilebilir: 5 saniyede bir anlik goruntu ve is parcacigi
//! basina bir `GetThreadTimes`. `KOZMOS_OLCUM=0` kapatir.

use std::collections::HashMap;
use std::time::{Duration, Instant};

/// Olcumu ayri bir is parcaciginda baslatir (oyun calistirilirken bir kez).
pub fn start() {
    if std::env::var("KOZMOS_OLCUM").is_ok_and(|v| matches!(v.trim(), "0" | "off" | "kapali")) {
        return;
    }
    let every = std::env::var("KOZMOS_OLCUM_SN")
        .ok()
        .and_then(|v| v.trim().parse::<u64>().ok())
        .filter(|s| (1..=60).contains(s))
        .unwrap_or(5);
    let spawned = std::thread::Builder::new()
        .name("kozmos-olcum".into())
        .stack_size(256 * 1024)
        .spawn(move || run(Duration::from_secs(every)));
    if let Err(e) = spawned {
        tracing::warn!(target: "kozmos::olcum", "kozmos olcum baslatilamadi: {e}");
    }
}

/// Is parcacigi adini gruba indirger: sondaki sayilari ve ayiraclari atar
/// ("thin-3" -> "thin", "worker #12" -> "worker"). Adsizlar "adsiz" olur.
fn group_of(name: &str) -> String {
    let t = name.trim();
    if t.is_empty() {
        return "adsiz".to_string();
    }
    let cut = t.trim_end_matches(|c: char| c.is_ascii_digit() || matches!(c, '-' | '_' | '#' | ' ' | '.' | ':' | '(' | ')' | '[' | ']'));
    if cut.is_empty() { t.to_string() } else { cut.to_string() }
}

struct Seen {
    total_100ns: u64,
}

fn run(every: Duration) {
    let logical = std::thread::available_parallelism().map_or(1, |n| n.get());
    tracing::info!(
        target: "kozmos::olcum",
        "kozmos olcum: acik, {} sn arayla; %100 = 1 tam mantiksal cekirdek, makinede {logical} mantiksal cekirdek",
        every.as_secs()
    );
    let mut seen: HashMap<u32, Seen> = HashMap::new();
    let mut last = Instant::now();
    let mut last_sys = imp::system_times();
    // Ilk tur yalniz taban okur.
    for (tid, name, t) in imp::threads() {
        let _ = name;
        seen.insert(tid, Seen { total_100ns: t });
    }
    loop {
        std::thread::sleep(every);
        let now = Instant::now();
        let wall_100ns = now.duration_since(last).as_nanos() as f64 / 100.0;
        last = now;
        if wall_100ns <= 0.0 {
            continue;
        }
        let mut next: HashMap<u32, Seen> = HashMap::with_capacity(seen.len() + 8);
        let mut per_thread: Vec<(f64, u32, String)> = Vec::new();
        let mut groups: HashMap<String, (f64, u32)> = HashMap::new();
        let mut proc_total = 0.0f64;
        for (tid, name, t) in imp::threads() {
            let before = seen.get(&tid).map_or(0, |s| s.total_100ns);
            let delta = t.saturating_sub(before) as f64;
            let pct = delta * 100.0 / wall_100ns;
            proc_total += pct;
            let g = groups.entry(group_of(&name)).or_insert((0.0, 0));
            g.0 += pct;
            g.1 += 1;
            if pct >= 1.0 {
                per_thread.push((pct, tid, name));
            }
            next.insert(tid, Seen { total_100ns: t });
        }
        seen = next;
        let sys = imp::system_times();
        let sys_pct = match (last_sys, sys) {
            (Some((i0, k0, u0)), Some((i1, k1, u1))) => {
                let total = (k1.saturating_sub(k0) + u1.saturating_sub(u0)) as f64;
                let idle = i1.saturating_sub(i0) as f64;
                if total > 0.0 { ((total - idle) * 100.0 / total).clamp(0.0, 100.0) } else { 0.0 }
            }
            _ => 0.0,
        };
        last_sys = sys;

        let mut gv: Vec<(String, f64, u32)> = groups.into_iter().map(|(k, (p, n))| (k, p, n)).collect();
        gv.sort_by(|a, b| b.1.total_cmp(&a.1));
        let gtext: Vec<String> = gv
            .iter()
            .filter(|g| g.1 >= 1.0)
            .take(12)
            .map(|(k, p, n)| format!("{k} x{n} %{p:.0}"))
            .collect();
        per_thread.sort_by(|a, b| b.0.total_cmp(&a.0));
        let ttext: Vec<String> = per_thread
            .iter()
            .take(10)
            .map(|(p, tid, n)| format!("[{tid} {}] %{p:.0}", if n.trim().is_empty() { "adsiz" } else { n.trim() }))
            .collect();
        tracing::info!(
            target: "kozmos::olcum",
            "kozmos olcum: surec %{:.0} (makinenin %{:.0}'i), tum sistem %{sys_pct:.0}; gruplar: {}",
            proc_total,
            proc_total / logical as f64,
            gtext.join(", ")
        );
        tracing::info!(target: "kozmos::olcum", "kozmos olcum: en yogun is parcaciklari: {}", ttext.join(", "));
    }
}

#[cfg(windows)]
mod imp {
    use std::ffi::c_void;

    type Handle = *mut c_void;

    #[repr(C)]
    #[derive(Default, Clone, Copy)]
    struct FileTime {
        low: u32,
        high: u32,
    }

    impl FileTime {
        fn get(self) -> u64 {
            (u64::from(self.high) << 32) | u64::from(self.low)
        }
    }

    #[repr(C)]
    struct ThreadEntry32 {
        size: u32,
        usage: u32,
        thread_id: u32,
        owner_process_id: u32,
        base_pri: i32,
        delta_pri: i32,
        flags: u32,
    }

    const TH32CS_SNAPTHREAD: u32 = 0x0000_0004;
    const THREAD_QUERY_LIMITED_INFORMATION: u32 = 0x0800;

    #[link(name = "kernel32")]
    unsafe extern "system" {
        fn CreateToolhelp32Snapshot(flags: u32, process_id: u32) -> Handle;
        fn Thread32First(snapshot: Handle, entry: *mut ThreadEntry32) -> i32;
        fn Thread32Next(snapshot: Handle, entry: *mut ThreadEntry32) -> i32;
        fn OpenThread(access: u32, inherit: i32, thread_id: u32) -> Handle;
        fn CloseHandle(handle: Handle) -> i32;
        fn GetThreadTimes(thread: Handle, creation: *mut FileTime, exit: *mut FileTime, kernel: *mut FileTime, user: *mut FileTime) -> i32;
        fn GetCurrentProcessId() -> u32;
        fn GetSystemTimes(idle: *mut FileTime, kernel: *mut FileTime, user: *mut FileTime) -> i32;
        fn GetModuleHandleW(name: *const u16) -> *mut c_void;
        fn GetProcAddress(module: *mut c_void, name: *const u8) -> *mut c_void;
        fn LocalFree(mem: *mut c_void) -> *mut c_void;
    }

    type GetThreadDescriptionFn = unsafe extern "system" fn(Handle, *mut *mut u16) -> i32;

    fn describe_fn() -> Option<GetThreadDescriptionFn> {
        static F: std::sync::OnceLock<usize> = std::sync::OnceLock::new();
        let addr = *F.get_or_init(|| {
            let name: Vec<u16> = "kernel32.dll".encode_utf16().chain(std::iter::once(0)).collect();
            // SAFETY: NUL ile biten gecerli dizgeler; kernel32 her surecte yuklu.
            unsafe {
                let m = GetModuleHandleW(name.as_ptr());
                if m.is_null() { 0 } else { GetProcAddress(m, c"GetThreadDescription".as_ptr().cast()) as usize }
            }
        });
        // SAFETY: adres GetProcAddress'ten geldi ve imza Windows SDK'dakiyle ayni.
        (addr != 0).then(|| unsafe { std::mem::transmute::<usize, GetThreadDescriptionFn>(addr) })
    }

    fn thread_name(h: Handle) -> String {
        let Some(f) = describe_fn() else { return String::new() };
        let mut p: *mut u16 = std::ptr::null_mut();
        // SAFETY: h gecerli bir is parcacigi tanitici; p cikis isaretcisi.
        let hr = unsafe { f(h, &mut p) };
        if hr < 0 || p.is_null() {
            return String::new();
        }
        // SAFETY: p, NUL ile biten ve LocalFree ile birakilmasi gereken bir UTF-16 dizgedir.
        unsafe {
            let mut n = 0usize;
            while *p.add(n) != 0 && n < 256 {
                n += 1;
            }
            let s = String::from_utf16_lossy(std::slice::from_raw_parts(p, n));
            LocalFree(p.cast());
            s
        }
    }

    /// Bu surecin is parcaciklari: (kimlik, ad, kullanici+cekirdek zamani 100 ns).
    pub(super) fn threads() -> Vec<(u32, String, u64)> {
        let mut out = Vec::new();
        // SAFETY: yalniz Win32 sorgulari; her acilan tanitici kapatilir.
        unsafe {
            let pid = GetCurrentProcessId();
            let snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
            if snap.is_null() || snap as isize == -1 {
                return out;
            }
            let mut e = ThreadEntry32 { size: std::mem::size_of::<ThreadEntry32>() as u32, usage: 0, thread_id: 0, owner_process_id: 0, base_pri: 0, delta_pri: 0, flags: 0 };
            let mut ok = Thread32First(snap, &mut e) != 0;
            while ok {
                if e.owner_process_id == pid {
                    let h = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, 0, e.thread_id);
                    if !h.is_null() {
                        let (mut c, mut x, mut k, mut u) = (FileTime::default(), FileTime::default(), FileTime::default(), FileTime::default());
                        if GetThreadTimes(h, &mut c, &mut x, &mut k, &mut u) != 0 {
                            out.push((e.thread_id, thread_name(h), k.get() + u.get()));
                        }
                        CloseHandle(h);
                    }
                }
                e.size = std::mem::size_of::<ThreadEntry32>() as u32;
                ok = Thread32Next(snap, &mut e) != 0;
            }
            CloseHandle(snap);
        }
        out
    }

    /// Tum sistem: (bosta, cekirdek, kullanici) 100 ns; cekirdek bostayi da icerir.
    pub(super) fn system_times() -> Option<(u64, u64, u64)> {
        let (mut i, mut k, mut u) = (FileTime::default(), FileTime::default(), FileTime::default());
        // SAFETY: cikis isaretcileri gecerli.
        (unsafe { GetSystemTimes(&mut i, &mut k, &mut u) } != 0).then(|| (i.get(), k.get(), u.get()))
    }
}

#[cfg(not(windows))]
mod imp {
    pub(super) fn threads() -> Vec<(u32, String, u64)> {
        Vec::new()
    }
    pub(super) fn system_times() -> Option<(u64, u64, u64)> {
        None
    }
}

#[cfg(test)]
mod tests {
    use super::group_of;

    #[test]
    fn gruplar() {
        assert_eq!(group_of("thin-3"), "thin");
        assert_eq!(group_of("worker #12"), "worker");
        assert_eq!(group_of(""), "adsiz");
        assert_eq!(group_of("larp-main"), "larp-main");
        assert_eq!(group_of("42"), "42");
    }
}
