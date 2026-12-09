# Linrad 2026 — kod inceleme notu

**Tarih:** 2026-12-09  
**İncelenen sürüm:** `main` — 0.6.1 ses yolu; en güncel commit ayrıca yalnızca release notlarını CI içinde üretme değişikliği içeriyor.  
**Kapsam:** Özellikle `src/gui/audio.cpp` içindeki miniaudio callback/adaptif tampon ve paylaşımlı ses kuyruğu. Bu, tüm eski Linrad DSP kodunun satır satır denetimi veya derleme/test sonucu değildir.

## Bulgu 1 — Gerçek zamanlı ses callback'inde dosya I/O

**Önem:** Orta — ses kesilmesi/underrun riski, yalnızca `LINRAD_AUDIO_LOG` etkinse.

`src/gui/audio.cpp:108-109` callback içinde `getenv()`, `fopen()` ve her callback çağrısında `fprintf()` çalıştırıyor. Dosya açma ve özellikle `fprintf`/stdio kilidi disk veya başka bir thread yüzünden bekleyebilir. Bu fonksiyon miniaudio'nun gerçek zamanlı ses thread'inde olduğundan, bekleme ses bloğunun zamanında üretilmesini engelleyip tam da ölçülmek istenen gap/latency davranışını bozabilir. İlk callback'teki yerel statik başlatma da ek bir kilit/işlem maliyeti yaratabilir.

**Öneri:** Ortam değişkenini ve log dosyasını ses aygıtı başlatılırken, callback dışından hazırla. Callback yalnızca sabit boyutlu, önceden ayrılmış lock-free/SPSC bir log kuyruğuna kısa bir kayıt bıraksın; ayrı bir thread kuyruğu dosyaya yazsın. Kuyruk dolarsa kaydı düşür, ses thread'ini bekletme. Alternatif olarak callback içi loglamayı kaldırıp sayaç/istatistikleri callback dışından örnekle.

**Doğrulama:** `LINRAD_AUDIO_LOG` açık/kapalı karşılaştırması yap; aynı SDR, sample rate ve ses aygıtında callback süresi, gap sayısı ve ölçülen gecikmeyi kaydet. Log açıkken gap artıyorsa bulgu doğrulanır.

## Bulgu 2 — Paylaşımlı ses kuyruğunda açık bellek sıralaması yok

**Önem:** Düşük/orta — taşınabilirlik ve eşzamanlılık sağlamlığı; belirli bir platformda gözlenen arıza iddiası değildir.

`src/engine/engine_shared.h` içinde `audio_written` ve `audio_read` volatile sayaçlar; `audio[]` ise sıradan `int16_t` belleği. Arayüz callback'i ile motor ayrı thread/process'lerde ses örneklerini ve sayaçları paylaşırken, `volatile` tek başına C/C++ bellek sıralaması veya atomik yayınlama/alma garantisi vermez. Üreticinin örnekleri yazmasının, ardından `audio_written` değerini yayımlamasının ve tüketicinin bu sırayla okumasının sözleşmesi kodda açıkça kurulmamış.

**Öneri:** Paylaşımlı ABI'yi ve Windows/Linux süreçler arası kullanımını dikkate alarak SPSC ring-buffer protokolünü açıkça tanımla: örnekleri yaz → release-store ile write index'i yayımla; tüketici acquire-load ile index'i al → örnekleri oku. ABI/derleyici uyumluluğu için uygun atomik türlerin süreçler arası desteklendiğini doğrula; değilse platforma özgü memory barrier/IPC primitive kullan. Sadece alanlara `volatile` eklemek çözüm değildir.

**Doğrulama:** Windows ve Linux'ta yüksek örnekleme hızı/CPU yükü altında uzun süreli test; ring taşması/underrun sayaçları ve sıra doğrulama canary'si. Önce mevcut hedef derleyicilerin paylaşımlı atomik davranışı doğrulanmalı.

## Genel değerlendirme

0.6.0'daki ikinci FFT kuyruğunu boşaltma yaklaşımı ve 0.6.1'deki adaptif player buffer değişikliği, gecikme sorununu doğrudan hedefliyor. Bu incelemede yeni bir DSP/FFT matematik hatasını doğrulayacak kanıt bulmadım. En somut düzeltme adayı, gerçek zamanlı callback içindeki isteğe bağlı dosya loglamasını callback dışına taşımak. Eşzamanlılık notu ise sağlamlaştırma önerisidir; mevcut donanımda kesin bozulma olarak sunulmamalıdır.

## Kaynaklar

- [audio.cpp](../src/gui/audio.cpp) — callback içi loglama ve ses kuyruğu tüketimi.
- [engine_shared.h](../src/engine/engine_shared.h) — paylaşımlı ses buffer'ı ve sayaçları.
- [0.6.1 commit](https://github.com/gobris/linrad-2026/commit/ce94d8afdddc23788714521023dae1f5a9f2afad)
- [Güncel CI/release-notes commit](https://github.com/gobris/linrad-2026/commit/fc8e7bde71ece8a716438eac5e53228ee6e98ed4)

## Durum — 0.6.2'de yapılanlar

**Bulgu 1 — düzeltildi.** Callback içindeki `LINRAD_AUDIO_LOG` loglaması tamamen kaldırıldı: callback artık dosya açmıyor, `getenv` ve stdio kullanmıyor, yerel statik başlatması da yok. Bu log yalnızca 0.5.0 geliştirilirken tamponu izlemek için konmuştu. Aynı bilgileri artık **Help > Delay diagnostics** ve durum satırı callback dışından gösteriyor: tampon, gap sayısı, ölçülen gecikme. Ayrı bir log kuyruğu ve yazıcı thread'i gerekmedi.

**Bulgu 2 — düzeltildi.** Üretici/tüketici sırası açıkça kuruldu:
- Motor (`modern_audio_out`, C): örnekleri `audio[]`'a yazar, sonra `__atomic_thread_fence(__ATOMIC_RELEASE)`, sonra `audio_written` değerini yazar.
- Arayüz (callback, C++): `audio_written` değerini okur, sonra `std::atomic_thread_fence(std::memory_order_acquire)`, sonra örnekleri okur.

Çit (fence) donanım ve derleyici düzeyindedir, paylaşımlı bellekte süreçler arasında da geçerlidir. Atomik bir türe geçmek ABI'yi değiştirirdi; o yüzden 32 bitlik hizalı sayaç `volatile` kaldı. Bu sayaçların okunup yazılması x86-64 üzerinde (MinGW ve GCC) bölünmez. Ters yöndeki `audio_read` sayacı yalnızca gecikme tahmini için okunuyor, onun arkasında veri yok; o yüzden çit eklenmedi. Spektrum için daha önce `__sync_synchronize` ile aynı düzen kurulmuştu.

**Doğrulama:** Linux ve Windows derlemeleri uyarısız geçti. Wine altında Quick ile ses ve Measure testi çalıştı. Uzun süreli yük testi henüz yapılmadı.

## Issue #1 — 0.7.0

**Synchronization.** The counters now use the compiler's atomic operations, not fences around plain accesses: the engine stores `audio_written` with `__atomic_store_n(..., __ATOMIC_RELEASE)`, the player loads it with `__atomic_load_n(..., __ATOMIC_ACQUIRE)`; `audio_read` is stored and loaded relaxed, as only the delay estimate uses it. These are the GCC builtins that C11 and C++11 atomics are made of, so the release/acquire pairing is the one of the standard. The build stops unless a 32 bit int is always lock-free (`__GCC_ATOMIC_INT_LOCK_FREE == 2`), both counters are aligned, and the ring length is a power of two. Lock-free atomics are address-free, which is what makes them valid between processes on shared memory. The whole protocol (one writer, one reader, wrap at 2^32 with differences as int32_t, what happens when the reader falls behind) is written at the fields in `engine_shared.h`.

**Stress test.** `linrad-2026-stress`, see `docs/AUDIO_STRESS_TEST.md`: engine and player without the window for any length of time, one CSV line a second (gaps, buffer and its highest, callback time and late callbacks, speed, engine load, longest wait for new sound, delay tests), and PASS/FAIL rules at the end. `--wrap` starts the counters 40 s before 2^32. CI runs it for 3 minutes on every push.

**What it found, and fixed in 0.7.0:**
- The engine gave its sound in lumps every 170 ms, sometimes 340 ms: mix2 was woken only by the narrowband loop, after the next second FFT, so it often missed a finished third FFT. In Quick the third FFT thread now wakes mix2 itself (`fft3.c`, same condition and event as `wcw.c`).
- Without a sound card the output thread handed on up to 85 ms at a time; in Quick the blocks are now 10 ms (5 ms with Low delay).
- The player grew its buffer a little after each gap and shrank it after 5 s, so it kept falling just short of the longest wait. It now measures how long the engine keeps it waiting and holds the buffer at the longest wait of the last 30 s plus a margin; far too much sound, as at the start, is skipped instead of played 2 % faster for half a minute.

Result on Linux with the null output, 4 minutes: no gaps after the start, the delay the same in every test (Quick 500 ms, Low delay 260 to 270 ms), the wrap without a gap. Still to do: an hour on Windows with a real sound card.
