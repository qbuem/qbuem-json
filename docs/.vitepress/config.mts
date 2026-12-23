import { defineConfig } from 'vitepress'
import { withMermaid } from 'vitepress-plugin-mermaid'

export default withMermaid(
    defineConfig({
        title: "qbuem-json",
        description: "Header-only C++20 JSON and CBOR library that maps JSON straight into structs, strictly by RFC 8259. Single header, no dependencies, reproducible benchmarks. small changes, big future.",
        base: '/qbuem-json/',
        lang: 'en-US',
        appearance: false,
        ignoreDeadLinks: [/\/api\/reference/],
        sitemap: {
            hostname: 'https://qbuem.com/qbuem-json/'
        },
        markdown: {
            math: true
        },
        transformPageData(pageData) {
            const canonicalUrl = `https://qbuem.com/qbuem-json/${pageData.relativePath}`
                .replace(/index\.md$/, '')
                .replace(/\.md$/, '.html')

            pageData.frontmatter.head ??= []
            pageData.frontmatter.head.push(['link', { rel: 'canonical', href: canonicalUrl }])

            // BreadcrumbList — tells Google the hierarchy of every page so it can
            // show structured breadcrumbs instead of raw URLs in search snippets.
            // Segments: "guide/parsing.md" → Home › Guide › Parsing & Access
            const segments = pageData.relativePath
                .replace(/\.md$/, '')
                .replace(/\/index$/, '')
                .split('/')
                .filter(Boolean)

            const SECTION_LABELS: Record<string, string> = {
                guide: 'Guide',
                theory: 'Architecture',
                api: 'API Reference',
            }

            const items: { '@type': string; position: number; name: string; item: string }[] = [
                { '@type': 'ListItem', position: 1, name: 'Home', item: 'https://qbuem.com/qbuem-json/' }
            ]

            let accumulated = 'https://qbuem.com/qbuem-json'
            segments.forEach((seg, idx) => {
                accumulated += `/${seg}`
                const label = idx === 0
                    ? (SECTION_LABELS[seg] ?? (seg.charAt(0).toUpperCase() + seg.slice(1)))
                    : (pageData.title || seg.replace(/-/g, ' ').replace(/\b\w/g, c => c.toUpperCase()))
                items.push({
                    '@type': 'ListItem',
                    position: idx + 2,
                    name: label,
                    item: accumulated + (idx < segments.length - 1 ? '/' : '.html')
                })
            })

            if (items.length > 1) {
                pageData.frontmatter.head.push([
                    'script',
                    { type: 'application/ld+json' },
                    JSON.stringify({ '@context': 'https://schema.org', '@type': 'BreadcrumbList', itemListElement: items })
                ])
            }
        },
        head: [
            // Domain Redirect (github.io -> qbuem.com)
            ['script', {}, `
                (function() {
                    if (window.location.hostname === 'qbuem.github.io') {
                        var newUrl = window.location.href.replace('qbuem.github.io', 'qbuem.com');
                        window.location.replace(newUrl);
                    }
                })();
            `],

            // Google Site Verification
            ['meta', { name: 'google-site-verification', content: 'lyhYqUe6A757oe9CdwPEGxsyL7jHnqJ87ssXVuJdE_k' }],

            // AI-readable documentation index (llms.txt standard — https://llmstxt.org/)
            // Tells AI crawlers (GPTBot, ClaudeBot, PerplexityBot, etc.) where to find
            // structured documentation for RAG pipelines and LLM training.
            ['link', { rel: 'alternate', type: 'text/plain', title: 'LLMs.txt — AI-readable docs index', href: '/qbuem-json/llms.txt' }],

            // Preconnect — open TCP/TLS to font origins before CSS @import fires.
            // Cuts 100-300ms from first-contentful-paint on cold loads (Core Web Vitals).
            ['link', { rel: 'preconnect', href: 'https://fonts.googleapis.com' }],
            ['link', { rel: 'preconnect', href: 'https://fonts.gstatic.com', crossorigin: '' }],

            // Favicon — Google uses these to display the site icon in search result snippets.
            // SVG is preferred by modern browsers; ICO/PNG fallbacks cover older clients.
            ['link', { rel: 'icon', type: 'image/svg+xml', href: '/qbuem-json/favicon.svg' }],
            ['link', { rel: 'icon', type: 'image/png', sizes: '512x512', href: '/qbuem-json/logo.png' }],
            ['link', { rel: 'apple-touch-icon', sizes: '180x180', href: '/qbuem-json/apple-touch-icon.png' }],
            ['meta', { name: 'msapplication-TileImage', content: '/qbuem-json/logo.png' }],
            ['meta', { name: 'theme-color', content: '#0f2a5c' }],

            // SEO - Core
            ['meta', { name: 'keywords', content: 'C++ JSON, C++20 JSON library, strict JSON parser, SIMD JSON, AVX-512 JSON, zero-allocation JSON, high-performance JSON, C++ backend JSON, API DTO serialization, microservice JSON, JSON serializer, single header JSON, qbuem-json, CBOR C++, RFC 8949, binary serialization C++, C++ CBOR library, cbor-x interop, nlohmann alternative, simdjson alternative, RapidJSON alternative' }],
            ['meta', { name: 'author', content: 'qbuem-json Authors' }],
            ['meta', { name: 'robots', content: 'index, follow, max-image-preview:large' }],

            // Open Graph
            ['meta', { property: 'og:title', content: 'qbuem-json — strict JSON, straight into your structs' }],
            ['meta', { property: 'og:description', content: 'Header-only C++20 JSON and CBOR library that maps JSON straight into structs, strictly by RFC 8259. Single header, no dependencies.' }],
            ['meta', { property: 'og:image', content: 'https://qbuem.com/qbuem-json/banner.png' }],
            ['meta', { property: 'og:image:width', content: '1200' }],
            ['meta', { property: 'og:image:height', content: '630' }],
            ['meta', { property: 'og:image:type', content: 'image/png' }],
            ['meta', { property: 'og:image:alt', content: 'qbuem-json — C++20 JSON library' }],
            ['meta', { property: 'og:type', content: 'website' }],
            ['meta', { property: 'og:url', content: 'https://qbuem.com/qbuem-json/' }],
            ['meta', { property: 'og:site_name', content: 'qbuem-json' }],
            ['meta', { property: 'og:locale', content: 'en_US' }],

            // Twitter Card
            ['meta', { name: 'twitter:card', content: 'summary_large_image' }],
            ['meta', { name: 'twitter:title', content: 'qbuem-json — strict JSON, straight into your structs' }],
            ['meta', { name: 'twitter:description', content: 'Header-only C++20 JSON and CBOR library that maps JSON straight into structs, strictly by RFC 8259. With measurements that show where it wins and where it does not.' }],
            ['meta', { name: 'twitter:image', content: 'https://qbuem.com/qbuem-json/banner.png' }],
            ['meta', { name: 'twitter:image:alt', content: 'qbuem-json — C++20 JSON library' }],

            // JSON-LD — five graph nodes in one block for minimal HTTP overhead.
            //
            // 1. Organization — logo used in Knowledge Panels and rich results.
            // 2. WebSite + SearchAction — activates Sitelinks Searchbox.
            // 3. SoftwareApplication — richer than SoftwareSourceCode; enables
            //    applicationCategory, featureList, and screenshot in search snippets.
            // 4. SoftwareSourceCode — code-specific signals (repository, language).
            // 5. HowTo — enables rich "how to use" step snippets in Google Search.
            // 6. FAQPage — enables FAQ accordion rich results.
            ['script', { type: 'application/ld+json' }, JSON.stringify({
                '@context': 'https://schema.org',
                '@graph': [
                    {
                        '@type': 'Organization',
                        '@id': 'https://qbuem.com/#organization',
                        name: 'qbuem',
                        url: 'https://qbuem.com/',
                        logo: {
                            '@type': 'ImageObject',
                            '@id': 'https://qbuem.com/qbuem-json/logo.png',
                            url: 'https://qbuem.com/qbuem-json/logo.png',
                            width: 512,
                            height: 512,
                            caption: 'qbuem-json logo'
                        },
                        sameAs: [
                            'https://github.com/qbuem'
                        ]
                    },
                    {
                        '@type': 'WebSite',
                        '@id': 'https://qbuem.com/qbuem-json/#website',
                        url: 'https://qbuem.com/qbuem-json/',
                        name: 'qbuem-json',
                        description: 'Header-only C++20 JSON and CBOR library that maps JSON straight into structs, strictly by RFC 8259.',
                        publisher: { '@id': 'https://qbuem.com/#organization' },
                        potentialAction: {
                            '@type': 'SearchAction',
                            target: {
                                '@type': 'EntryPoint',
                                urlTemplate: 'https://qbuem.com/qbuem-json/?search={search_term_string}'
                            },
                            'query-input': 'required name=search_term_string'
                        }
                    },
                    {
                        // SoftwareApplication enables richer snippets: applicationCategory,
                        // featureList, screenshot — these help both Google and AI models
                        // understand this is a developer library, not a website.
                        '@type': 'SoftwareApplication',
                        '@id': 'https://qbuem.com/qbuem-json/#application',
                        name: 'qbuem-json',
                        alternateName: ['qbuem json', 'qbuem-json library'],
                        description: 'qbuem-json is a header-only C++20 JSON library with two engines: direct mapping between JSON and structs, and a compact DOM for JSON of unknown shape. Both check RFC 8259 completely. Single header file, zero dependencies, Apache 2.0.',
                        url: 'https://qbuem.com/qbuem-json/',
                        applicationCategory: 'DeveloperApplication',
                        applicationSubCategory: 'C++ Library',
                        operatingSystem: 'Linux, macOS',
                        version: '2.0.0',
                        softwareVersion: '2.0.0',
                        releaseNotes: 'https://github.com/qbuem/qbuem-json/releases/tag/v2.0.0',
                        downloadUrl: 'https://github.com/qbuem/qbuem-json/releases/tag/v2.0.0',
                        installUrl: 'https://qbuem.com/qbuem-json/guide/getting-started',
                        license: 'https://www.apache.org/licenses/LICENSE-2.0',
                        keywords: 'C++ JSON library, C++20 JSON, strict JSON parser, SIMD JSON, AVX-512 JSON, zero-allocation JSON, high-performance JSON, C++ backend JSON, API DTO serialization, microservice JSON, JSON serializer, single header JSON, header-only JSON, CBOR C++, RFC 8949 CBOR, binary serialization C++, nlohmann alternative, simdjson alternative, RapidJSON alternative',
                        featureList: [
                            'AVX-512 and ARM NEON SIMD acceleration',
                            'Flat tape DOM, 8 bytes per value, memory kept between documents',
                            'Nexus Fusion: direct JSON-to-struct mapping (zero tape)',
                            'CBOR (RFC 8949) binary codec — same field list, cross-language (e.g. JS cbor-x)',
                            'Single header file, zero external dependencies',
                            'C++20 concepts-based API',
                            'RFC 8259, RFC 6901, RFC 6902, RFC 8949, RFC 9535 (JSONPath) compliant',
                            'IEEE 754 round-trip float correctness',
                            'Rich parse errors: line/column/offset + caret rendering (format_error)',
                            'Over 700 tests, 19 libFuzzer targets',
                            'STL container support (vector, map, optional, tuple, variant)',
                            'Enum support: integer by default, value-name via QBUEM_JSON_ENUM (JSON + CBOR)',
                            'Macro-free aggregate reflection: plain structs serialize/deserialize across JSON, CBOR, and the zero-tape fuse<T> with no QBUEM_JSON_FIELDS registration — including generic and nested aggregates (GCC/Clang)',
                            'Strict deserialization (qbuem::read_strict): missing required (non-optional) fields throw, for safe backend request DTOs',
                            'Field rename (member, "jsonKey") and skip-by-omission, across JSON/fuse/CBOR',
                            'NDJSON / JSON Lines streaming (read_lines / write_lines) in bounded memory',
                            'Canonical JSON (qbuem::canonicalize) — deterministic bytes for hashing/signing (RFC 8785-style)',
                            'JSONPath query (qbuem::query, RFC 9535: structural selectors + filter selectors [?...] with comparisons, existence tests, &&/||/!, length()/count()/value())',
                            'WebAssembly build (browser & Node): validate, canonicalize, JSONPath via Emscripten',
                            'SAX-style event visitor (qbuem::visit / sax_parse) for transcoding & inspection',
                            'JSON diff + complete RFC 6902 applier (qbuem::diff / apply_patch) for state sync',
                            'Generic/template types via QBUEM_JSON_FIELDS_TPL (one registration, all instantiations)',
                            'Published comparison with yyjson, simdjson, Glaze, RapidJSON and nlohmann/json, run in CI',
                            'Apache 2.0 license — free for commercial use',
                            'C, Python, Rust, Go, and WebAssembly bindings'
                        ],
                        screenshot: {
                            '@type': 'ImageObject',
                            url: 'https://qbuem.com/qbuem-json/banner.png',
                            width: 1200,
                            height: 630,
                            caption: 'qbuem-json — C++20 JSON library banner'
                        },
                        author: { '@id': 'https://qbuem.com/#organization' },
                        publisher: { '@id': 'https://qbuem.com/#organization' },
                        offers: {
                            '@type': 'Offer',
                            price: '0',
                            priceCurrency: 'USD'
                        }
                    },
                    {
                        '@type': 'SoftwareSourceCode',
                        '@id': 'https://qbuem.com/qbuem-json/#software',
                        name: 'qbuem-json',
                        description: 'Header-only C++20 JSON and CBOR library that maps JSON straight into structs, strictly by RFC 8259.',
                        url: 'https://qbuem.com/qbuem-json/',
                        codeRepository: 'https://github.com/qbuem/qbuem-json',
                        programmingLanguage: {
                            '@type': 'ComputerLanguage',
                            name: 'C++',
                            version: 'C++20',
                            url: 'https://en.cppreference.com/w/cpp/20'
                        },
                        runtimePlatform: 'C++20',
                        targetProduct: { '@id': 'https://qbuem.com/qbuem-json/#application' },
                        version: '2.0.0',
                        license: 'https://www.apache.org/licenses/LICENSE-2.0',
                        keywords: 'C++, JSON, SIMD, AVX-512, High-Performance, HFT, parser, serializer, zero-allocation',
                        author: { '@id': 'https://qbuem.com/#organization' }
                    },
                    {
                        // HowTo schema — enables step-by-step rich snippets for
                        // "how to use qbuem-json" queries in Google Search.
                        '@type': 'HowTo',
                        '@id': 'https://qbuem.com/qbuem-json/#howto',
                        name: 'How to use qbuem-json in a C++ project',
                        description: 'qbuem-json is a single-header C++20 JSON library. Add the header to your project, register your structs with QBUEM_JSON_FIELDS, then use qbuem::parse / qbuem::read / qbuem::fuse to deserialize and qbuem::write to serialize.',
                        image: 'https://qbuem.com/qbuem-json/banner.png',
                        totalTime: 'PT5M',
                        supply: [
                            { '@type': 'HowToSupply', name: 'C++20 compiler (GCC 13+, Clang 18+, or Apple Clang)' },
                            { '@type': 'HowToSupply', name: 'qbuem_json.hpp (single header file)' }
                        ],
                        step: [
                            {
                                '@type': 'HowToStep',
                                position: 1,
                                name: 'Download the header',
                                text: 'Copy qbuem_json.hpp into your project: wget https://raw.githubusercontent.com/qbuem/qbuem-json/main/include/qbuem_json/qbuem_json.hpp',
                                url: 'https://qbuem.com/qbuem-json/guide/getting-started#option-a-single-header-drop-in'
                            },
                            {
                                '@type': 'HowToStep',
                                position: 2,
                                name: 'Include the header and parse JSON',
                                text: 'Include <qbuem_json/qbuem_json.hpp>. Create a qbuem::Document and call qbuem::parse(doc, json_string) to get a qbuem::Value root. Access fields with root["key"].as<T>().',
                                url: 'https://qbuem.com/qbuem-json/guide/parsing'
                            },
                            {
                                '@type': 'HowToStep',
                                position: 3,
                                name: 'Register your struct with QBUEM_JSON_FIELDS',
                                text: 'Define your struct, then add QBUEM_JSON_FIELDS(MyStruct, field1, field2, ...) outside the struct at namespace scope. Use qbuem::read<MyStruct>(json) or qbuem::fuse<MyStruct>(json) to deserialize.',
                                url: 'https://qbuem.com/qbuem-json/guide/mapping'
                            },
                            {
                                '@type': 'HowToStep',
                                position: 4,
                                name: 'Serialize to JSON',
                                text: 'Call qbuem::write(my_struct) to get a compact JSON string, or qbuem::write(my_struct, 2) for pretty-printed output. For parsed documents use value.dump().',
                                url: 'https://qbuem.com/qbuem-json/guide/serialization'
                            },
                            {
                                '@type': 'HowToStep',
                                position: 5,
                                name: 'Compile with C++20',
                                text: 'Compile with: g++ -std=c++20 -O3 -march=native my_app.cpp -o my_app',
                                url: 'https://qbuem.com/qbuem-json/guide/getting-started#build-configuration'
                            }
                        ]
                    },
                    {
                        // FAQPage schema — enables FAQ accordion rich results in Google Search.
                        // These questions are the most common ones developers ask when
                        // evaluating or starting with a new JSON library.
                        '@type': 'FAQPage',
                        '@id': 'https://qbuem.com/qbuem-json/#faq',
                        mainEntity: [
                            {
                                '@type': 'Question',
                                name: 'What is qbuem-json?',
                                acceptedAnswer: {
                                    '@type': 'Answer',
                                    text: 'qbuem-json is a header-only C++20 JSON library with two engines: a DOM (flat tape) for JSON of unknown shape, and Nexus Fusion, which fills structs directly. It is distributed as a single header file with zero external dependencies and is licensed under Apache 2.0.'
                                }
                            },
                            {
                                '@type': 'Question',
                                name: 'How do I install qbuem-json?',
                                acceptedAnswer: {
                                    '@type': 'Answer',
                                    text: 'Option A (recommended): copy qbuem_json.hpp into your project with: wget https://raw.githubusercontent.com/qbuem/qbuem-json/main/include/qbuem_json/qbuem_json.hpp. Option B: use CMake FetchContent. Option C: clone the repository and build with cmake. All options require a C++20 compiler (GCC 13+, Clang 18+, or Apple Clang).'
                                }
                            },
                            {
                                '@type': 'Question',
                                name: 'How do I parse JSON with qbuem-json?',
                                acceptedAnswer: {
                                    '@type': 'Answer',
                                    text: 'Create a qbuem::Document and call qbuem::parse(doc, json_string). Access values with root["key"].as<T>(). For struct mapping, add QBUEM_JSON_FIELDS(MyStruct, fields...) outside the struct and call qbuem::read<MyStruct>(json) or qbuem::fuse<MyStruct>(json) for zero-tape mapping.'
                                }
                            },
                            {
                                '@type': 'Question',
                                name: 'How does qbuem-json compare to nlohmann/json, simdjson, and RapidJSON?',
                                acceptedAnswer: {
                                    '@type': 'Answer',
                                    text: 'For JSON into structs and back it is faster than all three, because it does not build a DOM. For documents of unknown shape it is several times faster than RapidJSON and nlohmann/json with the same checks, but simdjson is faster on x86-64, and yyjson is faster when a program visits every value. The Benchmarks page has the full tables.'
                                }
                            },
                            {
                                '@type': 'Question',
                                name: 'What is the QBUEM_JSON_FIELDS macro and where should I put it?',
                                acceptedAnswer: {
                                    '@type': 'Answer',
                                    text: 'QBUEM_JSON_FIELDS(StructName, field1, field2, ...) registers a struct for automatic JSON serialization and deserialization. It must be placed OUTSIDE the struct body at namespace scope. Placing it inside the struct breaks ADL (Argument-Dependent Lookup) and will cause compile errors. It supports up to 32 fields and works with nested structs and STL containers automatically.'
                                }
                            },
                            {
                                '@type': 'Question',
                                name: 'What is Nexus Fusion and when should I use it?',
                                acceptedAnswer: {
                                    '@type': 'Answer',
                                    text: 'Nexus Fusion is qbuem-json\'s zero-tape engine. Instead of building a DOM tape first, it streams JSON bytes directly into struct fields, routing each key by a compile-time key hash for O(1) dispatch. Use qbuem::fuse<T>() instead of qbuem::read<T>() when you need minimum latency (50–230 ns) on a known-schema DTO — e.g. the request-handling hot path of a high-throughput C++ backend. Register the struct with QBUEM_JSON_FIELDS for the macro\'s compile-time switch dispatch, or — on GCC/Clang — fuse a plain aggregate (including generic and nested) macro-free via reflection, at a small dispatch cost on very wide structs.'
                                }
                            },
                            {
                                '@type': 'Question',
                                name: 'Can qbuem-json serialize to binary (CBOR)?',
                                acceptedAnswer: {
                                    '@type': 'Answer',
                                    text: 'Yes. The same QBUEM_JSON_FIELDS registration also drives a CBOR (RFC 8949) binary codec: qbuem::cbor::encode<T>() and qbuem::cbor::decode<T>(). CBOR is self-describing, so the bytes decode in any language (for example the JavaScript cbor-x library) with no shared schema. Payloads are smaller than JSON; the decoder is fully bounds-checked and fuzzed for untrusted network input.'
                                }
                            },
                            {
                                '@type': 'Question',
                                name: 'Does qbuem-json support Windows?',
                                acceptedAnswer: {
                                    '@type': 'Answer',
                                    text: 'No. qbuem-json supports Linux (x86_64 and aarch64) and macOS (Apple Silicon) only. Windows is not supported.'
                                }
                            },
                            {
                                '@type': 'Question',
                                name: 'Is qbuem-json free for commercial use?',
                                acceptedAnswer: {
                                    '@type': 'Answer',
                                    text: 'Yes. qbuem-json is released under the Apache License 2.0, which is a permissive open-source license that allows commercial use, modification, and distribution.'
                                }
                            }
                        ]
                    }
                ]
            })]
        ],
        themeConfig: {
            logo: '/logo.svg',
            nav: [
                { text: 'Guide', link: '/guide/introduction' },
                { text: 'Architecture', link: '/theory/architecture' },
                { text: 'CBOR', link: '/guide/cbor' },
                { text: 'Benchmarks', link: '/guide/benchmarks' },
                { text: 'Correctness', link: '/guide/correctness' },
                {
                    text: 'API Reference',
                    items: [
                        { text: 'Manual Reference', link: '/api/index' },
                        { text: 'Doxygen (Auto-generated)', link: '/api/reference/index.html', target: '_blank', rel: 'noreferrer' }
                    ]
                },
                {
                    text: 'v2.0.0',
                    items: [
                        { text: 'Release Notes', link: 'https://github.com/qbuem/qbuem-json/releases/tag/v2.0.0' },
                        { text: 'All Releases', link: 'https://github.com/qbuem/qbuem-json/releases' }
                    ]
                }
            ],

            sidebar: {
                '/guide/': [
                    {
                        text: 'Introduction',
                        items: [
                            { text: 'What is qbuem-json?', link: '/guide/introduction' },
                            { text: 'Getting Started', link: '/guide/getting-started' },
                            { text: 'Coming from RapidJSON', link: '/guide/from-rapidjson' },
                            { text: 'Correctness & Safety', link: '/guide/correctness' },
                            { text: 'Vision & Roadmap', link: '/guide/vision' },
                            { text: 'Acknowledgments', link: '/guide/acknowledgments' }
                        ]
                    },
                    {
                        text: 'Usage Guide',
                        items: [
                            { text: 'Parsing & Access', link: '/guide/parsing' },
                            { text: 'Serialization', link: '/guide/serialization' },
                            { text: 'CBOR (Binary)', link: '/guide/cbor' },
                            { text: 'Object Mapping (Macros)', link: '/guide/mapping' },
                            { text: 'Error Handling', link: '/guide/errors' }
                        ]
                    },
                    {
                        text: 'Advanced',
                        items: [
                            { text: 'Custom Allocators', link: '/guide/allocators' },
                            { text: 'Threads', link: '/guide/threads' },
                            { text: 'Language Bindings', link: '/guide/bindings' },
                            { text: 'Low-Latency Patterns', link: '/guide/low-latency-patterns' },
                            { text: 'Compile-Time Performance', link: '/guide/compile-time' },
                            { text: 'Nexus Diagnostics', link: '/guide/nexus-diagnostics' },
                            { text: 'Debugging Guide', link: '/guide/debugging' }
                        ]
                    }
                ],
                '/theory/': [
                    {
                        text: 'Engineering Theory',
                        items: [
                            { text: 'The Tape Architecture', link: '/theory/architecture' },
                            { text: 'SIMD: Where It Helps', link: '/theory/simd' },
                            { text: 'Reading Numbers', link: '/theory/reading-numbers' },
                            { text: 'Writing Numbers', link: '/theory/numeric-serialization' },
                            { text: 'Zero-Allocation Principle', link: '/theory/zero-allocation' },
                            { text: 'Nexus Fusion (Zero-Tape)', link: '/theory/nexus-fusion' },
                            { text: 'CBOR Binary Codec', link: '/theory/cbor' }
                        ]
                    }
                ]
            },

            socialLinks: [
                { icon: 'github', link: 'https://github.com/qbuem/qbuem-json' }
            ],

            footer: {
                message: 'Released under the Apache 2.0 License. · <em>small changes, big future</em>',
                copyright: 'Copyright © 2026 qbuem · qbuem-json Authors'
            }
        },
        mermaid: {
            // Allow HTML in node labels so <br/> renders as a line-break
            // rather than being stripped/shown as raw text, which causes
            // nodes to overflow their bounding boxes.
            securityLevel: 'loose',
        }
    })
)
