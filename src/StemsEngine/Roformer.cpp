// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "StemsEngine/Roformer.h"

#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include "StemsEngine/StemSeparator.h"

#if DOCDJ_USE_ACCELERATE
 #include <Accelerate/Accelerate.h>
#elif DOCDJ_HAS_CBLAS
 #include <cblas.h>
#endif

namespace docdj
{
    // ================================================================== lecture des poids PyTorch

    namespace
    {
        /** Le strict nécessaire du format pickle (protocole 2) écrit par torch.save pour un state_dict. */
        struct PickleValue
        {
            enum Kind { none, mark, integer, text, list, dict, global, storage, tensor, other } kind = none;
            juce::int64 number = 0;
            juce::String string;                       // texte, nom global ou clé du stockage
            std::vector<PickleValue> items;            // liste, tuple ou dictionnaire (clé, valeur, clé…)
            std::vector<int> shape, stride;            // tenseur
            juce::int64 offset = 0;
        };

        bool runPickle (const juce::MemoryBlock& data, PickleValue& result, juce::String& error)
        {
            const auto* p = static_cast<const unsigned char*> (data.getData());
            const auto size = data.getSize();
            size_t pos = 0;
            std::vector<PickleValue> stack;
            std::map<juce::int64, PickleValue> memo;

            auto need = [&] (size_t n) { return pos + n <= size; };
            auto u32 = [&] { juce::uint32 v = 0; std::memcpy (&v, p + pos, 4); pos += 4; return juce::ByteOrder::swapIfBigEndian (v); };
            auto line = [&]
            {
                juce::String s;
                while (pos < size && p[pos] != '\n')
                    s += (char) p[pos++];
                ++pos;
                return s;
            };
            auto popToMark = [&]
            {
                std::vector<PickleValue> items;
                while (! stack.empty() && stack.back().kind != PickleValue::mark)
                {
                    items.insert (items.begin(), std::move (stack.back()));
                    stack.pop_back();
                }
                if (! stack.empty())
                    stack.pop_back();
                return items;
            };
            auto makeText = [] (juce::String s) { PickleValue v; v.kind = PickleValue::text; v.string = std::move (s); return v; };
            auto makeInt = [] (juce::int64 n) { PickleValue v; v.kind = PickleValue::integer; v.number = n; return v; };
            auto makeList = [] (std::vector<PickleValue> items) { PickleValue v; v.kind = PickleValue::list; v.items = std::move (items); return v; };

            while (pos < size)
            {
                const auto op = p[pos++];
                switch (op)
                {
                    case 0x80: ++pos; break;                                         // PROTO
                    case 0x95: pos += 8; break;                                      // FRAME
                    case '(':  { PickleValue m; m.kind = PickleValue::mark; stack.push_back (m); break; }
                    case ')':  stack.push_back (makeList ({})); break;              // EMPTY_TUPLE
                    case ']':  stack.push_back (makeList ({})); break;              // EMPTY_LIST
                    case '}':  { PickleValue d; d.kind = PickleValue::dict; stack.push_back (d); break; }
                    case 'N':  stack.push_back ({}); break;
                    case 0x88: stack.push_back (makeInt (1)); break;                // NEWTRUE
                    case 0x89: stack.push_back (makeInt (0)); break;                // NEWFALSE
                    case 'K':  if (! need (1)) return false; stack.push_back (makeInt (p[pos])); pos += 1; break;
                    case 'M':  if (! need (2)) return false; stack.push_back (makeInt (p[pos] | (p[pos + 1] << 8))); pos += 2; break;
                    case 'J':  if (! need (4)) return false; stack.push_back (makeInt ((juce::int32) u32())); break;
                    case 0x8a:                                                       // LONG1
                    {
                        const auto n = p[pos++];
                        juce::int64 v = 0;
                        for (int i = 0; i < n; ++i)
                            v |= (juce::int64) p[pos + (size_t) i] << (8 * i);
                        if (n > 0 && n < 8 && (p[pos + n - 1] & 0x80))
                            v -= (juce::int64) 1 << (8 * n);
                        pos += n;
                        stack.push_back (makeInt (v));
                        break;
                    }
                    case 'X':                                                        // BINUNICODE
                    {
                        if (! need (4)) return false;
                        const auto n = u32();
                        if (! need (n)) return false;
                        stack.push_back (makeText (juce::String::fromUTF8 ((const char*) p + pos, (int) n)));
                        pos += n;
                        break;
                    }
                    case 0x8c:                                                       // SHORT_BINUNICODE
                    {
                        const auto n = p[pos++];
                        stack.push_back (makeText (juce::String::fromUTF8 ((const char*) p + pos, (int) n)));
                        pos += n;
                        break;
                    }
                    case 'c':                                                        // GLOBAL
                    {
                        PickleValue g;
                        g.kind = PickleValue::global;
                        g.string = line();
                        g.string << "." << line();
                        stack.push_back (g);
                        break;
                    }
                    case 0x93:                                                       // STACK_GLOBAL
                    {
                        auto name = stack.back(); stack.pop_back();
                        auto module = stack.back(); stack.pop_back();
                        PickleValue g;
                        g.kind = PickleValue::global;
                        g.string = module.string + "." + name.string;
                        stack.push_back (g);
                        break;
                    }
                    case 'q': memo[p[pos++]] = stack.back(); break;                  // BINPUT
                    case 'r': memo[(juce::int64) u32()] = stack.back(); break;       // LONG_BINPUT
                    case 0x94: memo[(juce::int64) memo.size()] = stack.back(); break; // MEMOIZE
                    case 'h': stack.push_back (memo[p[pos++]]); break;               // BINGET
                    case 'j': stack.push_back (memo[(juce::int64) u32()]); break;    // LONG_BINGET
                    case 't': stack.push_back (makeList (popToMark())); break;       // TUPLE
                    case 0x85: { auto a = stack.back(); stack.pop_back(); stack.push_back (makeList ({ a })); break; }
                    case 0x86: { auto b = stack.back(); stack.pop_back(); auto a = stack.back(); stack.pop_back(); stack.push_back (makeList ({ a, b })); break; }
                    case 0x87:
                    {
                        auto c = stack.back(); stack.pop_back();
                        auto b = stack.back(); stack.pop_back();
                        auto a = stack.back(); stack.pop_back();
                        stack.push_back (makeList ({ a, b, c }));
                        break;
                    }
                    case 'l': stack.push_back (makeList (popToMark())); break;       // LIST
                    case 'a': { auto v = stack.back(); stack.pop_back(); stack.back().items.push_back (v); break; }
                    case 'e': { auto items = popToMark(); for (auto& v : items) stack.back().items.push_back (v); break; }
                    case 's':                                                        // SETITEM
                    {
                        auto value = stack.back(); stack.pop_back();
                        auto key = stack.back(); stack.pop_back();
                        stack.back().items.push_back (key);
                        stack.back().items.push_back (value);
                        break;
                    }
                    case 'u':                                                        // SETITEMS
                    {
                        auto items = popToMark();
                        for (auto& v : items)
                            stack.back().items.push_back (v);
                        break;
                    }
                    case 'Q':                                                        // BINPERSID : ('storage', type, clé, lieu, taille)
                    {
                        auto pid = stack.back(); stack.pop_back();
                        PickleValue s;
                        s.kind = PickleValue::storage;
                        if (pid.items.size() >= 3)
                        {
                            s.string = pid.items[2].string;
                            if (pid.items[1].kind == PickleValue::global && ! pid.items[1].string.contains ("FloatStorage"))
                            {
                                error = "Type de poids non pris en charge : " + pid.items[1].string;
                                return false;
                            }
                        }
                        stack.push_back (s);
                        break;
                    }
                    case 'R':                                                        // REDUCE
                    {
                        auto args = stack.back(); stack.pop_back();
                        auto callable = stack.back(); stack.pop_back();
                        PickleValue v;
                        if (callable.string.endsWith ("_rebuild_tensor_v2") && args.items.size() >= 4)
                        {
                            v.kind = PickleValue::tensor;
                            v.string = args.items[0].string;
                            v.offset = args.items[1].number;
                            for (auto& d : args.items[2].items) v.shape.push_back ((int) d.number);
                            for (auto& d : args.items[3].items) v.stride.push_back ((int) d.number);
                        }
                        else if (callable.string.endsWith ("OrderedDict"))
                            v.kind = PickleValue::dict;
                        else
                            v.kind = PickleValue::other;
                        stack.push_back (v);
                        break;
                    }
                    case 'b': stack.pop_back(); break;                               // BUILD : état ignoré
                    case 'G': pos += 8; stack.push_back (makeInt (0)); break;        // BINFLOAT (inutile ici)
                    case '.':                                                        // STOP
                        if (stack.empty())
                            return false;
                        result = stack.back();
                        return true;
                    default:
                        error = "Format de poids inconnu (code pickle " + juce::String::toHexString ((int) op) + ")";
                        return false;
                }
            }
            return false;
        }
    }

    bool TorchCheckpoint::load (const juce::File& file, juce::String& error)
    {
        tensors.clear();
        juce::ZipFile zip (file);
        int pickleIndex = -1;
        for (int i = 0; i < zip.getNumEntries(); ++i)
            if (zip.getEntry (i)->filename.endsWith ("data.pkl"))
                pickleIndex = i;
        if (pickleIndex < 0)
        {
            error = juce::String::fromUTF8 ("Fichier de poids illisible : ") + file.getFileName();
            return false;
        }
        const auto prefix = zip.getEntry (pickleIndex)->filename.upToLastOccurrenceOf ("data.pkl", false, false);

        auto readEntry = [&zip] (const juce::String& name, juce::MemoryBlock& out)
        {
            const auto index = zip.getIndexOfFileName (name);
            if (index < 0)
                return false;
            std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (index));
            if (in == nullptr)
                return false;
            out.reset();
            in->readIntoMemoryBlock (out);
            return true;
        };

        juce::MemoryBlock pickle;
        PickleValue root;
        if (! readEntry (prefix + "data.pkl", pickle) || ! runPickle (pickle, root, error) || root.kind != PickleValue::dict)
        {
            if (error.isEmpty())
                error = juce::String::fromUTF8 ("Contenu des poids non reconnu.");
            return false;
        }

        juce::MemoryBlock raw;
        for (size_t i = 0; i + 1 < root.items.size(); i += 2)
        {
            const auto& key = root.items[i];
            const auto& value = root.items[i + 1];
            if (value.kind != PickleValue::tensor)
                continue;
            if (! readEntry (prefix + "data/" + value.string, raw))
            {
                error = juce::String::fromUTF8 ("Poids manquant : ") + key.string;
                return false;
            }
            Tensor t;
            t.shape = value.shape;
            size_t count = 1;
            for (auto d : t.shape)
                count *= (size_t) d;
            // Tenseur contigu attendu (c'est le cas d'un state_dict) ; sinon copie selon les pas.
            t.data.resize (count);
            const auto* source = static_cast<const float*> (raw.getData()) + value.offset;
            const auto available = raw.getSize() / sizeof (float) - (size_t) value.offset;
            bool contiguous = true;
            size_t expected = 1;
            for (int d = (int) t.shape.size() - 1; d >= 0; --d)
            {
                contiguous = contiguous && (t.shape[(size_t) d] == 1 || (size_t) value.stride[(size_t) d] == expected);
                expected *= (size_t) t.shape[(size_t) d];
            }
            if (! contiguous || count > available)
            {
                error = juce::String::fromUTF8 ("Poids non contigu : ") + key.string;
                return false;
            }
            for (size_t k = 0; k < count; ++k)
                t.data[k] = juce::ByteOrder::swapIfBigEndian (source[k]);
            tensors[key.string] = std::move (t);
        }
        return ! tensors.empty();
    }

    const TorchCheckpoint::Tensor* TorchCheckpoint::find (const juce::String& name) const
    {
        const auto it = tensors.find (name);
        return it != tensors.end() ? &it->second : nullptr;
    }

    // ================================================================== calcul

    namespace
    {
        /** Une petite réserve de fils : run (n, f) appelle f (début, fin) sur des tranches de [0, n). */
        class Pool
        {
        public:
            Pool()
            {
                // Un cœur reste libre pour l'interface (le son a sa propre priorité temps réel).
                const auto n = juce::jlimit (1, 32, (int) std::thread::hardware_concurrency() - 1);
                for (int i = 1; i < n; ++i)
                    workers.emplace_back ([this] { loop(); });
            }

            ~Pool()
            {
                {
                    const std::lock_guard guard (mutex);
                    quit = true;
                }
                wake.notify_all();
                for (auto& w : workers)
                    w.join();
            }

            int size() const noexcept { return (int) workers.size() + 1; }

            void run (int count, const std::function<void (int, int)>& f, int minimumPerTask = 1)
            {
                const auto tasks = juce::jlimit (1, size() * 4, count / juce::jmax (1, minimumPerTask));
                if (tasks <= 1)
                {
                    if (count > 0)
                        f (0, count);
                    return;
                }
                {
                    const std::lock_guard guard (mutex);
                    job = &f;
                    jobCount = count;
                    jobTasks = tasks;
                    nextTask = 0;
                    pending = tasks;
                    ++generation;
                }
                wake.notify_all();
                work();
                std::unique_lock lock (mutex);
                done.wait (lock, [this] { return pending == 0; });
                job = nullptr;
            }

        private:
            void work()
            {
                for (;;)
                {
                    int task;
                    const std::function<void (int, int)>* f;
                    int count, tasks;
                    {
                        const std::lock_guard guard (mutex);
                        if (job == nullptr || nextTask >= jobTasks)
                            return;
                        task = nextTask++;
                        f = job;
                        count = jobCount;
                        tasks = jobTasks;
                    }
                    const auto begin = (int) ((juce::int64) count * task / tasks);
                    const auto end = (int) ((juce::int64) count * (task + 1) / tasks);
                    (*f) (begin, end);
                    const std::lock_guard guard (mutex);
                    if (--pending == 0)
                        done.notify_all();
                }
            }

            void loop()
            {
                juce::uint64 seen = 0;
                for (;;)
                {
                    {
                        std::unique_lock lock (mutex);
                        wake.wait (lock, [&] { return quit || (generation != seen && job != nullptr && nextTask < jobTasks); });
                        if (quit)
                            return;
                        seen = generation;
                    }
                    work();
                }
            }

            std::vector<std::thread> workers;
            std::mutex mutex;
            std::condition_variable wake, done;
            const std::function<void (int, int)>* job = nullptr;
            int jobCount = 0, jobTasks = 0, nextTask = 0, pending = 0;
            juce::uint64 generation = 0;
            bool quit = false;
        };

        Pool& pool()
        {
            static Pool instance;
            return instance;
        }

        /** Temps passé par étape (variable DOCDJ_PROFILE : affiché à la fin de chaque tranche). */
        struct Profile
        {
            std::map<std::string, double> seconds;
            bool enabled = juce::SystemStats::getEnvironmentVariable ("DOCDJ_PROFILE", {}).isNotEmpty();
        };
        Profile& profile()
        {
            static Profile p;
            return p;
        }
        struct Measure
        {
            explicit Measure (const char* n) : name (n), start (juce::Time::getMillisecondCounterHiRes()) {}
            ~Measure()
            {
                if (profile().enabled)
                    profile().seconds[name] += (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0;
            }
            const char* name;
            double start;
        };

        /** Vrai dans une tâche du pool : un calcul lancé de là reste sur ce fil (pas d'imbrication). */
        thread_local bool insidePoolTask = false;

        void parallel (int count, const std::function<void (int, int)>& f, int minimumPerTask = 1)
        {
            if (insidePoolTask)
            {
                f (0, count);
                return;
            }
            pool().run (count, [&f] (int begin, int end)
            {
                insidePoolTask = true;
                f (begin, end);
                insidePoolTask = false;
            }, minimumPerTask);
        }

        /** C[M×N] = A[M×K] · B[K×N] (+ C si accumulate). Matrices rangées par lignes. */
        void matmul (int M, int N, int K, const float* A, int lda, const float* B, int ldb, float* C, int ldc, bool accumulate)
        {
           #if DOCDJ_USE_ACCELERATE || DOCDJ_HAS_CBLAS
            cblas_sgemm (CblasRowMajor, CblasNoTrans, CblasNoTrans, M, N, K, 1.0f, A, lda, B, ldb, accumulate ? 1.0f : 0.0f, C, ldc);
           #else
            // Calcul maison : 4 lignes à la fois, colonnes par blocs de 256 (restent dans le cache L1).
            parallel ((M + 3) / 4, [=] (int begin, int end)
            {
                for (int block = begin; block < end; ++block)
                {
                    const auto i0 = block * 4;
                    const auto rows = juce::jmin (4, M - i0);
                    for (int j0 = 0; j0 < N; j0 += 256)
                    {
                        const auto cols = juce::jmin (256, N - j0);
                        float acc[4][256];
                        for (int r = 0; r < rows; ++r)
                            for (int j = 0; j < cols; ++j)
                                acc[r][j] = accumulate ? C[(size_t) (i0 + r) * (size_t) ldc + (size_t) (j0 + j)] : 0.0f;
                        for (int k = 0; k < K; ++k)
                        {
                            const float* b = B + (size_t) k * (size_t) ldb + (size_t) j0;
                            for (int r = 0; r < rows; ++r)
                            {
                                const auto a = A[(size_t) (i0 + r) * (size_t) lda + (size_t) k];
                                float* c = acc[r];
                                for (int j = 0; j < cols; ++j)
                                    c[j] += a * b[j];
                            }
                        }
                        for (int r = 0; r < rows; ++r)
                            std::memcpy (C + (size_t) (i0 + r) * (size_t) ldc + (size_t) j0, acc[r], (size_t) cols * sizeof (float));
                    }
                }
            }, 2);
           #endif
        }

        // Fonctions sans branche : le compilateur les calcule 4 ou 8 à la fois (SSE, NEON).

        /** exp(x) pour x ≤ 0 (erreur relative < 2e-7). */
        inline float expNegative (float x) noexcept
        {
            x = x < -86.0f ? -86.0f : x;
            const float t = x * 1.44269504089f;
            const float whole = (float) (int) (t - 0.5f);   // arrondi : f dans (−0,5 ; 0,5]
            const float f = t - whole;
            const float p = 1.0f + f * (0.693147182f + f * (0.240226507f + f * (0.0555041087f + f * (0.00961812911f
                                                       + f * (0.00133335581f + f * 0.000154035304f)))));
            return p * std::bit_cast<float> (((int) whole + 127) << 23);
        }

        inline float withSignOf (float magnitude, float sign) noexcept
        {
            return std::bit_cast<float> (std::bit_cast<std::uint32_t> (magnitude) | (std::bit_cast<std::uint32_t> (sign) & 0x80000000u));
        }

        inline float absolute (float x) noexcept
        {
            return std::bit_cast<float> (std::bit_cast<std::uint32_t> (x) & 0x7fffffffu);
        }

        inline float sigmoid (float x) noexcept
        {
            const float e = expNegative (-absolute (x));
            const float positive = 1.0f / (1.0f + e);
            return x >= 0.0f ? positive : 1.0f - positive;
        }

        inline float fastTanh (float x) noexcept
        {
            const float e = expNegative (-2.0f * absolute (x));
            return withSignOf ((1.0f - e) / (1.0f + e), x);
        }

        /** GELU exact (erf), erf par Abramowitz et Stegun 7.1.26 (erreur < 1,5e-7). */
        inline float gelu (float x) noexcept
        {
            const float z = absolute (x) * 0.70710678f;
            const float t = 1.0f / (1.0f + 0.3275911f * z);
            const float poly = t * (0.254829592f + t * (-0.284496736f + t * (1.421413741f + t * (-1.453152027f + t * 1.061405429f))));
            const float erfAbs = 1.0f - poly * expNegative (-z * z);
            return 0.5f * x * (1.0f + withSignOf (erfAbs, x));
        }

        /** RMSNorm (lucidrains) : x / ‖x‖ × √n × γ. */
        inline void rmsNorm (const float* x, float* y, int n, const float* gamma) noexcept
        {
            double sum = 0.0;
            for (int i = 0; i < n; ++i)
                sum += (double) x[i] * x[i];
            const auto scale = (float) (std::sqrt ((double) n) / juce::jmax (std::sqrt (sum), 1.0e-12));
            for (int i = 0; i < n; ++i)
                y[i] = x[i] * scale * gamma[i];
        }

        struct Linear
        {
            int in = 0, out = 0;
            std::vector<float> wt;   // transposée : in × out
            std::vector<float> bias;
        };

        struct TransformerWeights
        {
            std::vector<float> attentionNorm, feedForwardNorm, freqs;
            Linear qkv, gates, output, up, down;
        };

        struct BandWeights
        {
            int firstBin = 0, numBins = 0, width = 0;   // width = numBins × 2 canaux × 2 (réel, imaginaire)
            std::vector<float> norm;
            Linear in, hidden, mask;
        };

        constexpr std::array<int, BsRoformer::numBands> binsPerBand {
            2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
            4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
            12, 12, 12, 12, 12, 12, 12, 12,
            24, 24, 24, 24, 24, 24, 24, 24,
            48, 48, 48, 48, 48, 48, 48, 48,
            128, 129 };
    }

    struct BsRoformer::Weights
    {
        std::array<std::array<TransformerWeights, 2>, depth> layers;   // [couche][0 = temps, 1 = fréquence]
        std::vector<float> finalNorm;
        std::array<BandWeights, numBands> bands;
    };

    struct BsRoformer::Work
    {
        std::vector<float> tokens;                       // [trame][bande][dim]
        std::array<std::vector<std::complex<float>>, 2> spectrum;
        std::vector<float> mask;                         // [trame][(bin canal) × 2]
    };

    BsRoformer::BsRoformer() = default;
    BsRoformer::~BsRoformer() = default;

    const char* BsRoformer::getMatrixBackend() noexcept
    {
       #if DOCDJ_USE_ACCELERATE
        return "Accelerate";
       #elif DOCDJ_HAS_CBLAS
        return "BLAS";
       #else
        return "interne";
       #endif
    }

    bool BsRoformer::load (const juce::File& file, juce::String& error)
    {
        loaded = false;
        TorchCheckpoint checkpoint;
        if (! checkpoint.load (file, error))
            return false;

        auto w = std::make_unique<Weights>();
        auto vector = [&] (const juce::String& name, size_t size, std::vector<float>& out)
        {
            const auto* t = checkpoint.find (name);
            if (t == nullptr || t->size() != size)
            {
                error = juce::String::fromUTF8 ("Poids absent ou de mauvaise taille : ") + name;
                return false;
            }
            out = t->data;
            return true;
        };
        auto linear = [&] (const juce::String& name, int in, int out, bool withBias, Linear& l)
        {
            const auto* t = checkpoint.find (name + ".weight");
            if (t == nullptr || t->size() != (size_t) in * (size_t) out)
            {
                error = juce::String::fromUTF8 ("Poids absent ou de mauvaise taille : ") + name;
                return false;
            }
            l.in = in;
            l.out = out;
            l.wt.resize ((size_t) in * (size_t) out);
            for (int o = 0; o < out; ++o)
                for (int i = 0; i < in; ++i)
                    l.wt[(size_t) i * (size_t) out + (size_t) o] = t->data[(size_t) o * (size_t) in + (size_t) i];
            if (withBias)
                return vector (name + ".bias", (size_t) out, l.bias);
            return true;
        };

        for (int layer = 0; layer < depth; ++layer)
            for (int which = 0; which < 2; ++which)
            {
                auto& t = w->layers[(size_t) layer][(size_t) which];
                const auto p = "layers." + juce::String (layer) + "." + juce::String (which) + ".layers.0.";
                if (! vector (p + "0.norm.gamma", dim, t.attentionNorm) || ! vector (p + "0.rotary_embed.freqs", dimHead / 2, t.freqs)
                    || ! linear (p + "0.to_qkv", dim, 3 * heads * dimHead, false, t.qkv) || ! linear (p + "0.to_gates", dim, heads, true, t.gates)
                    || ! linear (p + "0.to_out.0", heads * dimHead, dim, false, t.output) || ! vector (p + "1.net.0.gamma", dim, t.feedForwardNorm)
                    || ! linear (p + "1.net.1", dim, 4 * dim, true, t.up) || ! linear (p + "1.net.4", 4 * dim, dim, true, t.down))
                    return false;
            }
        if (! vector ("final_norm.gamma", dim, w->finalNorm))
            return false;

        int bin = 0;
        for (int b = 0; b < numBands; ++b)
        {
            auto& band = w->bands[(size_t) b];
            band.firstBin = bin;
            band.numBins = binsPerBand[(size_t) b];
            band.width = band.numBins * 4;
            bin += band.numBins;
            const auto split = "band_split.to_features." + juce::String (b) + ".";
            const auto estimator = "mask_estimators.0.to_freqs." + juce::String (b) + ".0.";
            if (! vector (split + "0.gamma", (size_t) band.width, band.norm) || ! linear (split + "1", band.width, dim, true, band.in)
                || ! linear (estimator + "0", dim, 4 * dim, true, band.hidden) || ! linear (estimator + "2", 4 * dim, 2 * band.width, true, band.mask))
                return false;
        }
        jassert (bin == bins);

        weights = std::move (w);
        work = std::make_unique<Work>();
        work->tokens.resize ((size_t) frames * numBands * dim);
        work->mask.resize ((size_t) frames * bins * 4);
        loaded = true;
        return true;
    }

    namespace
    {
        /** Positions rotatives (rotary_embedding_torch, paires entrelacées) : cos et sin par position. */
        struct Rotary
        {
            std::vector<float> cosine, sine;   // [position][32]

            void prepare (const std::vector<float>& freqs, int length)
            {
                const auto half = (int) freqs.size();
                cosine.resize ((size_t) length * (size_t) half);
                sine.resize (cosine.size());
                for (int p = 0; p < length; ++p)
                    for (int i = 0; i < half; ++i)
                    {
                        const auto angle = (double) p * (double) freqs[(size_t) i];
                        cosine[(size_t) p * (size_t) half + (size_t) i] = (float) std::cos (angle);
                        sine[(size_t) p * (size_t) half + (size_t) i] = (float) std::sin (angle);
                    }
            }

            void apply (const float* x, float* y, int position, float scale) const noexcept
            {
                constexpr int half = BsRoformer::dimHead / 2;
                const float* c = cosine.data() + (size_t) position * half;
                const float* sn = sine.data() + (size_t) position * half;
                for (int i = 0; i < half; ++i)
                {
                    y[2 * i] = (x[2 * i] * c[i] - x[2 * i + 1] * sn[i]) * scale;
                    y[2 * i + 1] = (x[2 * i + 1] * c[i] + x[2 * i] * sn[i]) * scale;
                }
            }
        };

        /** Attention d'une tête sur une séquence de L positions : q, k, v pris dans qkv (L × 1536, lignes
            de pas qkvStride), sortie (× porte sigmoïde de la tête) écrite dans out (pas outStride).
            Échelle 1/√64. Longues séquences (le long du temps) : produits de matrices ; courtes : boucles. */
        void attention (const float* qkv, int qkvStride, const float* gates, int gatesStride, int L, const Rotary& rotary,
                        float* out, int outStride, int head, std::vector<float>& scratch)
        {
            constexpr int d = BsRoformer::dimHead;
            const auto qOffset = head * d, kOffset = BsRoformer::heads * d + head * d, vOffset = 2 * BsRoformer::heads * d + head * d;
            scratch.resize ((size_t) L * d * 4 + (size_t) L * L + (size_t) L);
            float* q = scratch.data();                  // L × d (tournée, × 1/8)
            float* kt = q + (size_t) L * d;             // d × L
            float* v = kt + (size_t) L * d;             // L × d
            float* o = v + (size_t) L * d;              // L × d
            float* scores = o + (size_t) L * d;         // L × L
            float* sums = scores + (size_t) L * L;      // L

            float rotated[d];
            for (int j = 0; j < L; ++j)
            {
                const float* row = qkv + (size_t) j * (size_t) qkvStride;
                rotary.apply (row + qOffset, q + (size_t) j * d, j, 0.125f);
                rotary.apply (row + kOffset, rotated, j, 1.0f);
                for (int c = 0; c < d; ++c)
                    kt[(size_t) c * (size_t) L + (size_t) j] = rotated[c];
                std::memcpy (v + (size_t) j * d, row + vOffset, d * sizeof (float));
            }

            matmul (L, L, d, q, d, kt, L, scores, L, false);   // scores = Q · Kᵀ
            for (int i = 0; i < L; ++i)
            {
                float* sc = scores + (size_t) i * (size_t) L;
                auto maximum = sc[0];
                for (int j = 1; j < L; ++j)
                    maximum = juce::jmax (maximum, sc[j]);
                float sum = 0.0f;
                for (int j = 0; j < L; ++j)
                {
                    sc[j] = expNegative (sc[j] - maximum);
                    sum += sc[j];
                }
                sums[i] = sum;
            }
            matmul (L, d, L, scores, L, v, d, o, d, false);    // o = softmax · V

            for (int i = 0; i < L; ++i)
            {
                const auto gate = sigmoid (gates[(size_t) i * (size_t) gatesStride + (size_t) head]) / sums[i];
                float* dest = out + (size_t) i * (size_t) outStride + (size_t) head * d;
                const float* src = o + (size_t) i * d;
                for (int c = 0; c < d; ++c)
                    dest[c] = src[c] * gate;
            }
        }

        /** y = x · W + b sur des lignes (avec pas), en tranches pour limiter la mémoire. */
        void applyLinear (const Linear& l, const float* x, int ldx, int rows, float* y, int ldy, bool accumulate)
        {
            matmul (rows, l.out, l.in, x, ldx, l.wt.data(), l.out, y, ldy, accumulate);
            if (! l.bias.empty())
                parallel (rows, [&] (int begin, int end)
                {
                    for (int r = begin; r < end; ++r)
                        juce::FloatVectorOperations::add (y + (size_t) r * (size_t) ldy, l.bias.data(), l.out);
                }, 64);
        }

        /** Un bloc transformeur (attention puis feed-forward, chacun avec sa connexion résiduelle)
            sur les jetons [trame][bande][dim], le long du temps (une séquence par bande) ou des
            fréquences (une séquence par trame). */
        void runTransformer (const TransformerWeights& w, std::vector<float>& tokens, bool alongTime)
        {
            constexpr int T = BsRoformer::frames, B = BsRoformer::numBands, D = BsRoformer::dim, H = BsRoformer::heads;
            constexpr int QKV = 3 * H * BsRoformer::dimHead;

            // --- attention
            Rotary rotary;
            rotary.prepare (w.freqs, alongTime ? T : B);
            if (alongTime)
            {
                std::vector<float> normed ((size_t) T * D), qkv ((size_t) T * QKV), gates ((size_t) T * H), attended ((size_t) T * D);
                for (int b = 0; b < B; ++b)
                {
                    float* rows = tokens.data() + (size_t) b * D;   // ligne t : rows + t × B × D
                    parallel (T, [&] (int begin, int end)
                    {
                        for (int t = begin; t < end; ++t)
                            rmsNorm (rows + (size_t) t * B * D, normed.data() + (size_t) t * D, D, w.attentionNorm.data());
                    }, 32);
                    {
                        const Measure m ("temps : projections");
                        applyLinear (w.qkv, normed.data(), D, T, qkv.data(), QKV, false);
                        applyLinear (w.gates, normed.data(), D, T, gates.data(), H, false);
                    }
                    const Measure m ("temps : attention");
                    parallel (H, [&] (int begin, int end)
                    {
                        std::vector<float> scratch;
                        for (int head = begin; head < end; ++head)
                            attention (qkv.data(), QKV, gates.data(), H, T, rotary, attended.data(), D, head, scratch);
                    });
                    matmul (T, D, D, attended.data(), D, w.output.wt.data(), D, rows, B * D, true);
                }
            }
            else
            {
                constexpr int group = 64;   // trames traitées ensemble
                std::vector<float> normed ((size_t) group * B * D), qkv ((size_t) group * B * QKV), gates ((size_t) group * B * H),
                                   attended ((size_t) group * B * D);
                for (int t0 = 0; t0 < T; t0 += group)
                {
                    const auto count = juce::jmin (group, T - t0);
                    const auto rows = count * B;
                    float* x = tokens.data() + (size_t) t0 * B * D;
                    parallel (rows, [&] (int begin, int end)
                    {
                        for (int r = begin; r < end; ++r)
                            rmsNorm (x + (size_t) r * D, normed.data() + (size_t) r * D, D, w.attentionNorm.data());
                    }, 64);
                    {
                        const Measure m ("fréquence : projections");
                        applyLinear (w.qkv, normed.data(), D, rows, qkv.data(), QKV, false);
                        applyLinear (w.gates, normed.data(), D, rows, gates.data(), H, false);
                    }
                    const Measure m ("fréquence : attention");
                    parallel (count * H, [&] (int begin, int end)
                    {
                        std::vector<float> scratch;
                        for (int task = begin; task < end; ++task)
                        {
                            const auto frame = task / H, head = task % H;
                            attention (qkv.data() + (size_t) frame * B * QKV, QKV, gates.data() + (size_t) frame * B * H, H, B, rotary,
                                       attended.data() + (size_t) frame * B * D, D, head, scratch);
                        }
                    }, 4);
                    matmul (rows, D, D, attended.data(), D, w.output.wt.data(), D, x, D, true);
                }
            }

            // --- feed-forward (toutes les lignes, par tranches de 2048)
            const Measure feedForward ("feed-forward");
            constexpr int chunkRows = 2048;
            std::vector<float> normed ((size_t) chunkRows * D), hidden ((size_t) chunkRows * 4 * D);
            const int totalRows = T * B;
            for (int r0 = 0; r0 < totalRows; r0 += chunkRows)
            {
                const auto rows = juce::jmin (chunkRows, totalRows - r0);
                float* x = tokens.data() + (size_t) r0 * D;
                parallel (rows, [&] (int begin, int end)
                {
                    for (int r = begin; r < end; ++r)
                        rmsNorm (x + (size_t) r * D, normed.data() + (size_t) r * D, D, w.feedForwardNorm.data());
                }, 64);
                applyLinear (w.up, normed.data(), D, rows, hidden.data(), 4 * D, false);
                parallel (rows, [&] (int begin, int end)
                {
                    for (size_t i = (size_t) begin * 4 * D; i < (size_t) end * 4 * D; ++i)
                        hidden[i] = gelu (hidden[i]);
                }, 64);
                matmul (rows, D, 4 * D, hidden.data(), 4 * D, w.down.wt.data(), D, x, D, true);
                parallel (rows, [&] (int begin, int end)
                {
                    for (int r = begin; r < end; ++r)
                        juce::FloatVectorOperations::add (x + (size_t) r * D, w.down.bias.data(), D);
                }, 64);
            }
        }
    }

    void BsRoformer::processChunk (const float* left, const float* right, float* vocalLeft, float* vocalRight)
    {
        jassert (loaded);
        auto& w = *weights;
        auto& k = *work;
        constexpr int T = frames, B = numBands, D = dim;

        // 1. STFT des deux canaux (comme torch.stft : Hann, center=True, bords en miroir).
        const Stft stft (fftSize, hop);
        int numFrames = 0;
        stft.forward (left, chunkSize, k.spectrum[0], numFrames);
        stft.forward (right, chunkSize, k.spectrum[1], numFrames);
        const Measure total ("total");
        jassert (numFrames == T);
        auto value = [&k] (int bin, int channel, int t) { return k.spectrum[(size_t) channel][(size_t) bin * T + (size_t) t]; };

        // 2. Découpage en 62 bandes : RMSNorm puis projection vers 512 valeurs par bande et par trame.
        for (int b = 0; b < B; ++b)
        {
            const auto& band = w.bands[(size_t) b];
            std::vector<float> input ((size_t) T * (size_t) band.width);
            parallel (T, [&] (int begin, int end)
            {
                std::vector<float> raw ((size_t) band.width);
                for (int t = begin; t < end; ++t)
                {
                    for (int f = 0; f < band.numBins; ++f)
                        for (int s = 0; s < 2; ++s)
                        {
                            const auto v = value (band.firstBin + f, s, t);
                            raw[(size_t) ((f * 2 + s) * 2)] = v.real();
                            raw[(size_t) ((f * 2 + s) * 2 + 1)] = v.imag();
                        }
                    rmsNorm (raw.data(), input.data() + (size_t) t * (size_t) band.width, band.width, band.norm.data());
                }
            }, 16);
            applyLinear (band.in, input.data(), band.width, T, k.tokens.data() + (size_t) b * D, B * D, false);
        }
        if (onIntermediate)
            onIntermediate ("bandsplit", k.tokens);

        // 3. 12 couches : attention le long du temps (par bande), puis le long des fréquences (par trame).
        for (int layer = 0; layer < depth; ++layer)
        {
            runTransformer (w.layers[(size_t) layer][0], k.tokens, true);
            if (layer == 0 && onIntermediate)
                onIntermediate ("time0", k.tokens);
            runTransformer (w.layers[(size_t) layer][1], k.tokens, false);
            if (layer == 0 && onIntermediate)
                onIntermediate ("freq0", k.tokens);
        }

        parallel (T * B, [&] (int begin, int end)
        {
            for (int r = begin; r < end; ++r)
                rmsNorm (k.tokens.data() + (size_t) r * D, k.tokens.data() + (size_t) r * D, D, w.finalNorm.data());
        }, 64);
        if (onIntermediate)
            onIntermediate ("final", k.tokens);

        // 4. Masque complexe, bande par bande : MLP (512 → 2048, tanh, → 2 × largeur) puis GLU.
        {
            const Measure m ("masque");
            std::vector<float> hidden ((size_t) T * 4 * D), out;
            for (int b = 0; b < B; ++b)
            {
                const auto& band = w.bands[(size_t) b];
                out.resize ((size_t) T * 2 * (size_t) band.width);
                applyLinear (band.hidden, k.tokens.data() + (size_t) b * D, B * D, T, hidden.data(), 4 * D, false);
                parallel (T, [&] (int begin, int end)
                {
                    for (size_t i = (size_t) begin * 4 * D; i < (size_t) end * 4 * D; ++i)
                        hidden[i] = fastTanh (hidden[i]);
                }, 32);
                applyLinear (band.mask, hidden.data(), 4 * D, T, out.data(), 2 * band.width, false);
                for (int t = 0; t < T; ++t)
                {
                    const float* o = out.data() + (size_t) t * 2 * (size_t) band.width;
                    float* m = k.mask.data() + (size_t) t * bins * 4 + (size_t) band.firstBin * 4;
                    for (int i = 0; i < band.width; ++i)
                        m[i] = o[i] * sigmoid (o[i + band.width]);
                }
            }
        }
        if (onIntermediate)
            onIntermediate ("mask", k.mask);

        // 5. Spectre × masque (complexe), case 0 (continu) à zéro, puis STFT inverse.
        std::vector<std::complex<float>> masked ((size_t) bins * T);
        float* outputs[2] = { vocalLeft, vocalRight };
        for (int s = 0; s < 2; ++s)
        {
            for (int f = 0; f < bins; ++f)
                for (int t = 0; t < T; ++t)
                {
                    const float* m = k.mask.data() + (size_t) t * bins * 4 + (size_t) (f * 2 + s) * 2;
                    masked[(size_t) f * T + (size_t) t] = f == 0 ? std::complex<float>() : value (f, s, t) * std::complex<float> (m[0], m[1]);
                }
            stft.inverse (masked, T, outputs[s], chunkSize);
        }
        if (profile().enabled)
        {
            juce::String text;
            for (auto& [name, seconds] : profile().seconds)
                text << juce::String::fromUTF8 (name.c_str()) << " " << juce::String (seconds, 1) << " s ; ";
            std::fprintf (stderr, "%s\n", text.toRawUTF8());
            profile().seconds.clear();
        }
    }

    bool BsRoformer::separate (const juce::AudioBuffer<float>& mix, juce::AudioBuffer<float>& vocals,
                               const std::function<bool (float)>& progress)
    {
        // Comme le code de référence : bords en miroir, tranches recouvertes de moitié, fondus de 10 %.
        const auto length = mix.getNumSamples();
        constexpr int step = chunkSize / 2, border = chunkSize - step, fade = chunkSize / 10;
        const bool padded = length > 2 * border;
        const auto total = padded ? length + 2 * border : length;

        juce::AudioBuffer<float> input (2, total);
        for (int c = 0; c < 2; ++c)
        {
            const float* src = mix.getReadPointer (juce::jmin (c, mix.getNumChannels() - 1));
            float* dst = input.getWritePointer (c);
            if (padded)
            {
                for (int i = 0; i < border; ++i)
                {
                    dst[i] = src[border - i];
                    dst[border + length + i] = src[length - 2 - i];
                }
                std::memcpy (dst + border, src, (size_t) length * sizeof (float));
            }
            else
                std::memcpy (dst, src, (size_t) length * sizeof (float));
        }

        juce::AudioBuffer<float> result (2, total), weight (1, total);
        result.clear();
        weight.clear();
        std::vector<float> partLeft (chunkSize), partRight (chunkSize), outLeft (chunkSize), outRight (chunkSize), window (chunkSize, 1.0f);
        const auto numChunks = (total + step - 1) / step;
        int index = 0;
        for (int start = 0; start < total; start += step, ++index)
        {
            if (progress && ! progress ((float) index / (float) numChunks))
                return false;
            const auto n = juce::jmin (chunkSize, total - start);
            float* parts[2] = { partLeft.data(), partRight.data() };
            for (int c = 0; c < 2; ++c)
            {
                const float* src = input.getReadPointer (c) + start;
                std::memcpy (parts[c], src, (size_t) n * sizeof (float));
                for (int i = n; i < chunkSize; ++i)   // fin : miroir (assez long) ou silence
                    parts[c][i] = n > chunkSize / 2 ? src[juce::jmax (0, 2 * (n - 1) - i)] : 0.0f;
            }
            processChunk (partLeft.data(), partRight.data(), outLeft.data(), outRight.data());

            for (int i = 0; i < chunkSize; ++i)
            {
                float w = 1.0f;
                if (i < fade && start > 0)
                    w = (float) i / (float) (fade - 1);
                if (i >= chunkSize - fade && start + step < total)
                    w = (float) (chunkSize - 1 - i) / (float) (fade - 1);
                window[(size_t) i] = w;
            }
            for (int i = 0; i < n; ++i)
            {
                result.addSample (0, start + i, outLeft[(size_t) i] * window[(size_t) i]);
                result.addSample (1, start + i, outRight[(size_t) i] * window[(size_t) i]);
                weight.addSample (0, start + i, window[(size_t) i]);
            }
        }

        vocals.setSize (2, length);
        const auto offset = padded ? border : 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < length; ++i)
            {
                const auto wsum = weight.getSample (0, offset + i);
                vocals.setSample (c, i, wsum > 1.0e-6f ? result.getSample (c, offset + i) / wsum : 0.0f);
            }
        return ! progress || progress (1.0f);
    }
}
