#include <formats/pk4/abi.h>
#include <formats/pk4/facade.hpp>

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace
{
constexpr std::size_t kBufferBytes = 4096U;

struct DiagState
{
    int reports = 0;
    abi_status_t status = ABI_STATUS_OK;
    std::uint32_t module = 0U;
};

void RecordDiag(void* userdata, const abi_diagnostic_record_t* record)
{
    auto* state = static_cast<DiagState*>(userdata);
    state->reports++;
    state->status = record->status;
    state->module = record->module_id;
}

std::string ToHex(const formats::pk4::Sha256Digest& digest)
{
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(digest.size() * 2U);
    for (const std::uint8_t b : digest)
    {
        out.push_back(kHex[b >> 4U]);
        out.push_back(kHex[b & 0x0FU]);
    }
    return out;
}

std::span<const std::uint8_t> AsBytes(std::string_view s)
{
    return {reinterpret_cast<const std::uint8_t*>(s.data()), s.size()};
}

void TestSha256(const formats::pk4::Codec& codec)
{
    const auto empty = codec.sha256({});
    assert(empty.has_value());
    assert(ToHex(*empty) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");

    const auto abc = codec.sha256(AsBytes("abc"));
    assert(abc.has_value());
    assert(ToHex(*abc) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

    const auto multi =
        codec.sha256(AsBytes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"));
    assert(multi.has_value());
    assert(ToHex(*multi) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

void TestPk4Archive(const formats::pk4::Codec& codec)
{
    static constexpr std::string_view kManifest = "schema = 2\nid = \"hd-ui\"\nname = \"HD UI\"\n";
    static constexpr std::string_view kAsset = "sprite-payload-bytes";
    const std::array<formats_pk4_input_entry_t, 2> entries_a = {{
        {"pack.toml", 9U, reinterpret_cast<const std::uint8_t*>(kManifest.data()), kManifest.size()},
        {"assets/ui.bin", 13U, reinterpret_cast<const std::uint8_t*>(kAsset.data()), kAsset.size()},
    }};
    const std::array<formats_pk4_input_entry_t, 2> entries_b = {{
        entries_a[1],
        entries_a[0],
    }};
    std::vector<std::uint8_t> arch_a(kBufferBytes, 0U);
    std::vector<std::uint8_t> arch_b(kBufferBytes, 0U);
    const auto size_a = codec.build_archive(entries_a, arch_a);
    const auto size_b = codec.build_archive(entries_b, arch_b);
    assert(size_a.has_value() && size_b.has_value());
    assert(*size_a == *size_b);
    assert(std::memcmp(arch_a.data(), arch_b.data(), *size_a) == 0);
    arch_a.resize(*size_a);

    std::array<formats_pk4_entry_info_t, 4> index{};
    const auto count = codec.index_archive(arch_a, index);
    assert(count.has_value() && *count == 2U);
    assert(std::string_view(index[0].path, index[0].path_length) == "assets/ui.bin");
    assert(std::string_view(index[1].path, index[1].path_length) == "pack.toml");

    std::vector<std::uint8_t> extracted(kBufferBytes, 0U);
    const auto ex_n = codec.extract_entry(arch_a, "assets/ui.bin", extracted);
    assert(ex_n.has_value() && *ex_n == kAsset.size());
    assert(std::memcmp(extracted.data(), kAsset.data(), kAsset.size()) == 0);
    assert(codec.extract_entry(arch_a, "missing.bin", extracted).error().status ==
           ABI_STATUS_NOT_FOUND);

    // Reject path traversal and duplicate paths on build.
    const std::array<formats_pk4_input_entry_t, 1> bad_path = {{
        {"../escape.bin", 13U, reinterpret_cast<const std::uint8_t*>(kAsset.data()), kAsset.size()},
    }};
    assert(!codec.build_archive(bad_path, arch_b).has_value());
    const std::array<formats_pk4_input_entry_t, 1> encoded_bad = {{
        {"assets/%2e%2e/x", 15U, reinterpret_cast<const std::uint8_t*>(kAsset.data()),
         kAsset.size()},
    }};
    assert(!codec.build_archive(encoded_bad, arch_b).has_value());
    const std::array<formats_pk4_input_entry_t, 2> dup_entries = {{entries_a[0], entries_a[0]}};
    assert(!codec.build_archive(dup_entries, arch_b).has_value());

    // Corrupt a payload byte and verify CRC-32 detection.
    arch_a[index[0].data_offset] ^= 0x01U;
    assert(codec.index_archive(arch_a, index).error().status == ABI_STATUS_CORRUPT_DATA);
}

void TestManifestV2(const formats::pk4::Codec& codec)
{
    static constexpr std::string_view kValid =
        "# Header comment\n"
        "schema = 2\n"
        "id = \"bof3-hd-textures\"\n"
        "name = \"HD Textures\"\n"
        "version = \"1.2.0\"\n"
        "category = \"textures\"\n"
        "min_engine_version = \"0.7.0\"\n";
    const auto parsed = codec.validate_manifest_v2(kValid);
    assert(parsed.has_value());
    assert(parsed->schema == 2U);
    assert(parsed->id == "bof3-hd-textures");
    assert(parsed->name == "HD Textures");
    assert(parsed->version == "1.2.0");
    assert(parsed->category == "textures");
    assert(parsed->min_engine_version == "0.7.0");

    assert(!codec.validate_manifest_v2("schema = 1\nid = \"a\"\nname = \"A\"\n").has_value());
    assert(!codec.validate_manifest_v2("schema = 2\nid = \"Bad_ID\"\nname = \"A\"\n").has_value());
    assert(!codec.validate_manifest_v2("schema = 2\nid = \"a\"\nname = \"   \"\n").has_value());
    assert(!codec.validate_manifest_v2("schema = 2\nid = \"a\"\nid = \"b\"\nname = \"A\"\n")
                .has_value());
    assert(!codec.validate_manifest_v2("schema = 2\nid = \"a\"\nname = \"A\"\nunknown = \"x\"\n")
                .has_value());
}

void TestSaveEnvelopeV2(const formats::pk4::Codec& codec)
{
    static constexpr std::string_view kPayload = "save-slot-payload-v2-data";
    std::vector<std::uint8_t> envelope(kBufferBytes, 0U);
    const auto enc_n = codec.encode_save_v2(FORMATS_PK4_SAVE_FLAG_COMPRESSED, AsBytes(kPayload),
                                            envelope);
    assert(enc_n.has_value());
    assert(*enc_n == FORMATS_PK4_SAVE_V2_HEADER_BYTES + kPayload.size());
    envelope.resize(*enc_n);

    const auto ver = codec.verify_save_v2(envelope);
    assert(ver.has_value() && ver->valid);
    assert(ver->version == 2U && ver->flags == FORMATS_PK4_SAVE_FLAG_COMPRESSED);
    assert(ver->payload_length == kPayload.size());

    std::vector<std::uint8_t> out_payload(kBufferBytes, 0U);
    std::uint32_t out_flags = 0U;
    const auto dec_n = codec.decode_save_v2(envelope, out_payload, &out_flags);
    assert(dec_n.has_value() && *dec_n == kPayload.size());
    assert(out_flags == FORMATS_PK4_SAVE_FLAG_COMPRESSED);
    assert(std::memcmp(out_payload.data(), kPayload.data(), kPayload.size()) == 0);

    // Tamper payload and ensure SHA-256 verification catches it.
    envelope[FORMATS_PK4_SAVE_V2_HEADER_BYTES] ^= 0x10U;
    assert(codec.verify_save_v2(envelope).error().status == ABI_STATUS_CORRUPT_DATA);
    assert(codec.decode_save_v2(envelope, out_payload).error().status == ABI_STATUS_CORRUPT_DATA);

    // Reject unknown flags on encode.
    assert(codec.encode_save_v2(0x80U, AsBytes(kPayload), envelope).error().status ==
           ABI_STATUS_UNSUPPORTED);
}

void TestCAbiAndDiagnostics()
{
    static_assert(offsetof(formats_pk4_api_t, header) == 0U);
    static_assert(offsetof(formats_pk4_sha256_request_t, header) == 0U);
    static_assert(offsetof(formats_pk4_save_verify_result_t, header) == 0U);
    const auto* api = formats_pk4_api();
    assert(api != nullptr && formats::pk4::api_compatible(api));

    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_PK4_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;

    const formats::pk4::Codec codec(api, &sink);
    assert(!codec.validate_manifest_v2("schema = 99").has_value());
    assert(state.reports == 1);
    assert(state.module == formats::pk4::kModuleId);
}
} // namespace

int main()
{
    const formats::pk4::Codec codec(formats_pk4_api());
    assert(codec.valid());
    TestSha256(codec);
    TestPk4Archive(codec);
    TestManifestV2(codec);
    TestSaveEnvelopeV2(codec);
    TestCAbiAndDiagnostics();
    std::printf("FORMATS_PK4_TEST_OK sha256_abc=ba7816bf...15ad\n");
    return 0;
}
