// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_signature.h"

#include "tests/support/content_fixture.h"

#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

// Made for these tests with minisign 0.11 (a key without a password,
// prehashed and legacy signatures) and OpenSSH 9.6's ssh-keygen (an
// Ed25519 key, comment author@example, and an RSA one), over kPackage.
constexpr std::string_view kPackage = "Reluva signature test package\n";
constexpr std::string_view kMinisignPublic = R"(untrusted comment: minisign public key B2FF1E45E6228E8A
RWSKjiLmRR7/suawDDl/YHT9D7suKnw6d7nOJje7y1tbvgQ9fZp+r7Zl
)";
constexpr std::string_view kMinisignPrehashed = R"(untrusted comment: signature from minisign secret key
RUSKjiLmRR7/suA3l5N81zHUiwO8eIS7eDg49afWB7V++uHiaUmUQp9fOkut1cjmjfWoqwr3BgPBa+MXR1WeA6wQ3bJluBj/mQg=
trusted comment: Test Mod 1.2
cBkcW75J8/bA+Vjxcic80/1rNoZFnPDf2WmSDLPDGAWXXMJTERvArZBI3TIJcrVqGQFnc0ePu+iKhqUtCz7MBA==
)";
constexpr std::string_view kMinisignLegacy = R"(untrusted comment: signature from minisign secret key
RWSKjiLmRR7/ssGj6liIWavtLRv09p7rSI3sk4DWL5mJIz/ML7ch09mpf16eFbs/D2YeJ4gR2dVT8AQtwRVzNfjnuqMlPA+p/AA=
trusted comment: legacy comment
nIfnOc4pmETBgsjJDUnPaR9HG0pwxrgBc9zod+ejGzqfvmk9PxkxdJ44uylmli3TxFTbJHeERb5N6+S/ctNQDg==
)";
constexpr std::string_view kSshSha512 = R"(-----BEGIN SSH SIGNATURE-----
U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAg2jNNdLsC+AAOdkFyeGGVdUh5Y4
4/jApnwiNnCCadrjYAAAAKcmVsdXZhLW1vZAAAAAAAAAAGc2hhNTEyAAAAUwAAAAtzc2gt
ZWQyNTUxOQAAAED+VQRZf/BTrIOH8MBM+dkr+kcGgF7OIzLIXDjnDVQ34oLbr6MNMPsZ6S
3Zx7VIh9C6Qi4crUFax9T/roPk27QF
-----END SSH SIGNATURE-----
)";
constexpr std::string_view kSshSha256 = R"(-----BEGIN SSH SIGNATURE-----
U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAg2jNNdLsC+AAOdkFyeGGVdUh5Y4
4/jApnwiNnCCadrjYAAAAKcmVsdXZhLW1vZAAAAAAAAAAGc2hhMjU2AAAAUwAAAAtzc2gt
ZWQyNTUxOQAAAEAXhbvt61zPCzOPpIvSk0AQaC8GP4exjqY+c6sl1YEflNPSvMri5eSDAN
S+oYMFivPypeDTlobHph3mkh8zv08O
-----END SSH SIGNATURE-----
)";
constexpr std::string_view kSshFile = R"(-----BEGIN SSH SIGNATURE-----
U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAg2jNNdLsC+AAOdkFyeGGVdUh5Y4
4/jApnwiNnCCadrjYAAAAEZmlsZQAAAAAAAAAGc2hhNTEyAAAAUwAAAAtzc2gtZWQyNTUx
OQAAAEC2fJTTUUPjzdOGykfjoRaaEsWFop6MAzTMNwQhNDfYvTo7Xjnh3Ach0rXluRhk4S
KLO/UMCOwxzioqQjfbrOcC
-----END SSH SIGNATURE-----
)";
constexpr std::string_view kSshRsa = R"(-----BEGIN SSH SIGNATURE-----
U1NIU0lHAAAAAQAAARcAAAAHc3NoLXJzYQAAAAMBAAEAAAEBALvOfm641ZBYQwBvh682I/
3BaRoEq6WG3ia8UEEYTJsXlk1XzHOwNw27/MZZ6iTvjc6liGbKcpqyFupDyLhrqMJ/MFE0
2TxuCK6ai9LVlFJga8FBrcPIDXQ5MxJdhck6kaqhKgWJ9+GmTjCWr6lxBzoWQ7zW6nc98W
K0f5ol3yXG9wUUYXfI6wn91eD+ckfa5IzD0s4zM4q6h88QYtOXRnWPJ1PO3OtnGynEzmaA
SnzitDYe60fRLbXVjSFZJPp6afWrLl7p+ODrbVYGTe/PZzKeuyyDR+DFI5jIlsILhUaGqd
7Aq6wqXuOfv4OnWwfppt2OdvlQiECtMU9W6vTiT78AAAAKcmVsdXZhLW1vZAAAAAAAAAAG
c2hhNTEyAAABFAAAAAxyc2Etc2hhMi01MTIAAAEApl3Z+DHNez91oLuqcxBZlcbv5MEH6B
aBeqYKqjjG1BG+NahaZy7c0/Z6IVIZg+mOk4IcD1H5QKdYv6LWAvQCXwH/ZKaiNwzXsGBu
kowg8wlVcsOnYKGzS9hYvoBZO85DhFvpGRzlPdv/WGRpPWsrr3ktiTwec0cvYW3Dl+AyEI
SePehrm71cXXODzyldoUzIgY7+5r39wSEIhsT2T78u3Mq2VL/eIZo52oHYPXq2eu3sc06g
H/n6j9frKCL/RxNa4mnB/DA1M1e9BDlS1nHDRrNNRuRmr7lAoQKbdMQCsr9aWOBx0AAoGl
vndNdMjcoxBIn31aROWBOWPssmYpn1NA==
-----END SSH SIGNATURE-----
)";
constexpr std::string_view kMinisignSecret = R"(untrusted comment: minisign encrypted secret key
RWQAAEIyAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAio4i5kUe/7IvuCnJpVGOP5hC58Oq9hMQdf0Q5/AWJyZDF/61Yv+OSOawDDl/YHT9D7suKnw6d7nOJje7y1tbvgQ9fZp+r7ZlAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=
)";
// The same key, its trusted comment with a BEL in it; the Ed25519 SSH
// signature with its key's type changed to one no SSH key has.
constexpr std::string_view kMinisignBell =
    "untrusted comment: signature from minisign secret key\nRUSKjiLmRR7/suA3l5N81zHUiwO8eIS7eDg49afWB7V++uHiaUmUQp9fOkut1cjmjfWoqwr3BgPBa+MXR1WeA6wQ3bJluBj/mQg=\ntrusted comment: bell\ahere\nDpqaQh4qo0Z7b20H/3ev+hs43IzIT1rLYUoTHPqCIXayU8zh9f4IXpo3ALIyzb+5qvKtPeoiVhJen9EdFbyaAQ==\n";
constexpr std::string_view kSshOtherType = R"(-----BEGIN SSH SIGNATURE-----
U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTgAAAAg2jNNdLsC+AAOdkFyeGGVdUh5Y4
4/jApnwiNnCCadrjYAAAAKcmVsdXZhLW1vZAAAAAAAAAAGc2hhNTEyAAAAUwAAAAtzc2gt
ZWQyNTUxOQAAAED+VQRZf/BTrIOH8MBM+dkr+kcGgF7OIzLIXDjnDVQ34oLbr6MNMPsZ6S
3Zx7VIh9C6Qi4crUFax9T/roPk27QF
-----END SSH SIGNATURE-----
)";
constexpr std::string_view kMinisignId = "B2FF1E45E6228E8A";
constexpr std::string_view kMinisignKey = "RWSKjiLmRR7/suawDDl/YHT9D7suKnw6d7nOJje7y1tbvgQ9fZp+r7Zl";
constexpr std::string_view kSshId = "SHA256:jIBDexdmnMHiOM71ohiB9ncNCDP7+sX6VdE9WUiTih0";
constexpr std::string_view kSshKey = "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAINozTXS7AvgADnZBcnhhlXVIeWOOP4wKZ8IjZwgmna42";
constexpr std::string_view kMismatch = "The signature doesn't match";

std::filesystem::path package(const std::filesystem::path &tmp, std::string_view text = kPackage) {
    const auto file = tmp / "pack.zip";
    writeFile(file, std::string(text));
    return file;
}

ContentSignatureCheck check(const std::filesystem::path &file, std::string_view signature,
                            std::vector<std::string> keys = {}, Error *error = nullptr) {
    ContentSignatureCheck out;
    out.unchecked = "(untouched)";
    const Error e = checkContentSignature(file, signature, keys, out);
    if (error)
        *error = e;
    else
        CHECK(succeeded(e));
    return out;
}

// The message of checking `signature`, which has to fail.
std::string refused(const std::filesystem::path &file, std::string_view signature,
                    std::vector<std::string> keys = {std::string(kMinisignPublic)}) {
    Error e;
    const auto out = check(file, signature, std::move(keys), &e);
    CHECK(e && out.unchecked == "(untouched)");
    return e.message;
}

// `text` with its line `index` (from 0) replaced.
std::string withLine(std::string_view text, size_t index, std::string_view line) {
    std::string out;
    size_t at = 0;
    for (size_t i = 0; at < text.size(); ++i) {
        const size_t end = text.find('\n', at);
        out += i == index ? std::string(line) : std::string(text.substr(at, end - at));
        out += '\n';
        at = end + 1;
    }
    return out;
}

void testMinisign(const std::filesystem::path &tmp) {
    const auto file = package(tmp);
    const std::vector<std::string> keys{std::string(kMinisignPublic)};
    auto out = check(file, kMinisignPrehashed, keys);
    CHECK((out == ContentSignatureCheck{
                      {"minisign", std::string(kMinisignId), std::string(kMinisignKey)}, "Test Mod 1.2", ""}));
    out = check(file, kMinisignLegacy, keys);
    CHECK((out == ContentSignatureCheck{
                      {"minisign", std::string(kMinisignId), std::string(kMinisignKey)}, "legacy comment", ""}));
    // The key line alone does as well as its file, and other keys are passed over.
    std::string other;
    std::string otherPublic;
    CHECK(succeeded(makeContentSigningKey(other, otherPublic)));
    CHECK(check(file, kMinisignPrehashed, {otherPublic, std::string(kMinisignKey)}).unchecked.empty());
    // Without its key: signed, but not checked.
    out = check(file, kMinisignPrehashed, {otherPublic});
    CHECK(out.signer.id == kMinisignId && out.signer.key.empty() && out.comment == "Test Mod 1.2" &&
          !out.unchecked.empty());
    // A signed comment that isn't text is shown as such.
    CHECK(check(file, kMinisignBell, keys).comment == "(not text)");
    // Windows line ends are the same signature.
    std::string crlf;
    for (const char c : kMinisignPrehashed)
        crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
    CHECK(check(file, crlf, keys).unchecked.empty());

    // Changed since: refused, in either form.
    const auto changed = package(tmp / "changed", "Reluva signature test package?\n");
    CHECK(refused(changed, kMinisignPrehashed).starts_with(kMismatch));
    CHECK(refused(changed, kMinisignLegacy).starts_with(kMismatch));
    // So is a trusted comment changed, which the second signature covers.
    CHECK(refused(file, withLine(kMinisignPrehashed, 2, "trusted comment: Test Mod 9.9")).starts_with(kMismatch));
    // And either signature taken from the other form.
    const auto legacyLine = std::string(kMinisignLegacy).substr(kMinisignLegacy.find('\n') + 1, 100);
    CHECK(refused(file, withLine(kMinisignPrehashed, 1, legacyLine)).starts_with(kMismatch));

    // Not a signature at all.
    for (const std::string &bad :
         {std::string(), std::string("untrusted comment: x\n"), withLine(kMinisignPrehashed, 0, "comment: x"),
          withLine(kMinisignPrehashed, 1, "RUSKjiLmRR7/suA3l5N81zHUiwO8eIS7eDg49afWB7V"),
          withLine(kMinisignPrehashed, 1,
                   "RVSKjiLmRR7/suA3l5N81zHUiwO8eIS7eDg49afWB7V++uHiaUmUQp9fOkut1cjmjfWoqwr3BgPBa+"
                   "MXR1WeA6wQ3bJluBj/mQg="),
          withLine(kMinisignPrehashed, 2, "comment: x"), withLine(kMinisignPrehashed, 3, "cBkc")})
        CHECK(refused(file, bad).starts_with("Not a"));
    CHECK(refused(file, std::string(kMinisignPrehashed) + std::string(64 * 1024, '\n')) == "Not a signature: too long");
}

void testBase64(const std::filesystem::path &tmp) {
    const auto file = package(tmp);
    // Only strict base64 is a signature: padding where it belongs, no bits left over.
    const std::string line(kMinisignPrehashed.substr(kMinisignPrehashed.find('\n') + 1, 100));
    CHECK(line.ends_with("Qg="));
    for (const std::string &bad :
         {line.substr(0, line.size() - 1), line.substr(0, line.size() - 3) + "Qh=",
          line.substr(0, line.size() - 3) + "Q==", line.substr(0, 10) + "=" + line.substr(11),
          line.substr(0, 10) + "*" + line.substr(11), line + "AAAA", line.substr(0, line.size() - 4) + "mQ=A"})
        CHECK(refused(file, withLine(kMinisignPrehashed, 1, bad)).starts_with("Not a"));
}

void testSsh(const std::filesystem::path &tmp) {
    const auto file = package(tmp);
    for (const auto signature : {kSshSha512, kSshSha256})
        CHECK((check(file, signature) ==
               ContentSignatureCheck{{"SSH", std::string(kSshId), std::string(kSshKey)}, "", ""}));
    // Made for another use: genuine, but not for this.
    auto out = check(file, kSshFile);
    CHECK(out.signer.id == kSshId && out.signer.key == kSshKey && out.unchecked.starts_with("Signed for another"));
    // A key of another type: told, not checked, even where its bytes would check as Ed25519's.
    out = check(file, kSshOtherType);
    CHECK(out.signer.key.starts_with("ssh-ed25518 ") && out.unchecked == "Reluva checks only Ed25519 SSH keys");
    out = check(file, kSshRsa);
    CHECK(out.signer.format == "SSH" && out.signer.key.starts_with("ssh-rsa AAAAB3") &&
          out.signer.id == "SHA256:9x32vTYMPOdXRVgh9TOH9QwTlODnMpjzOKYPv1acb/U" &&
          out.unchecked == "Reluva checks only Ed25519 SSH keys");

    const auto changed = package(tmp / "changed", "Reluva signature test package?\n");
    CHECK(refused(changed, kSshSha512).starts_with(kMismatch));
    CHECK(refused(changed, kSshSha256).starts_with(kMismatch));
    // Damaged armour or contents.
    const std::string armour(kSshSha512);
    for (const std::string &bad :
         {armour.substr(0, armour.find("-----END")), "text\n" + armour,
          withLine(armour, 1, "V1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAg2jNNdLsC+AAOdkFyeGGVdUh5Y4"),
          withLine(armour, 1, "U1NIU0lHAAAAAgAAADMAAAALc3NoLWVkMjU1MTkAAAAg2jNNdLsC+AAOdkFyeGGVdUh5Y4"),
          withLine(armour, 4, "3Zx7VIh9C6Qi4crUFax9T/roPk27QFAAAA"),
          withLine(armour, 4, "3Zx7VIh9C6Qi4crUFax9T/roPk27"), armour + armour,
          "-----BEGIN SSH SIGNATURE-----\n" + armour})
        CHECK(refused(file, bad).starts_with("Not a"));
}

void testSign(const std::filesystem::path &tmp) {
    const auto file = package(tmp);
    std::string secret;
    std::string publicKey;
    CHECK(succeeded(makeContentSigningKey(secret, publicKey)));
    std::string signature;
    CHECK(succeeded(signContentFile(file, secret, "My Mod 1.0", signature)));
    // Checked with nothing else: Reluva's signature carries its key.
    const auto out = check(file, signature);
    CHECK(out.unchecked.empty() && out.signer.format == "minisign" && out.comment == "My Mod 1.0" &&
          publicKey.find(out.signer.key) != publicKey.npos && publicKey.find(out.signer.id) != publicKey.npos);
    CHECK(refused(package(tmp / "changed", "other"), signature).starts_with(kMismatch));
    // minisign's own key signs the same way.
    CHECK(succeeded(signContentFile(file, kMinisignSecret, "Test", signature)));
    CHECK(check(file, signature).signer.key == kMinisignKey);

    // Keys it can't use.
    CHECK(signContentFile(file, secret, "two\nlines", signature));
    CHECK(signContentFile(file, kMinisignPublic, "x", signature));
    CHECK(signContentFile(file, "", "x", signature));
    const std::string line(kMinisignSecret.substr(kMinisignSecret.find('\n') + 1, 212));
    std::string encrypted =
        std::string(kMinisignSecret.substr(0, kMinisignSecret.find('\n') + 1)) + "RWRTYw" + line.substr(6) + "\n";
    const Error e = signContentFile(file, encrypted, "x", signature);
    CHECK(e && e.message.starts_with("This secret key is encrypted"));
    // A secret whose public half isn't its seed's: refused, not a key that signs what never checks.
    std::string mismatched = std::string(kMinisignSecret);
    const size_t at = mismatched.find("YHT9D7");
    CHECK(at != mismatched.npos);
    mismatched.replace(at, 6, "YHT9D8");
    CHECK(signContentFile(file, mismatched, "x", signature));
    CHECK(signContentFile(tmp / "missing.zip", secret, "x", signature));
}

void testPins(const std::filesystem::path &tmp) {
    const auto file = tmp / "signers.txt";
    ContentSignerPins pins{{"stale", {}}};
    CHECK(succeeded(loadContentSignerPins(file, pins)) && pins.empty());
    pins = {{"id:car-pack", {"minisign", std::string(kMinisignId), std::string(kMinisignKey)}},
            {"name:Ünï mod", {"SSH", std::string(kSshId), std::string(kSshKey)}}};
    CHECK(succeeded(saveContentSignerPins(file, pins)));
    ContentSignerPins read;
    CHECK(succeeded(loadContentSignerPins(file, read)) && read == pins);
    for (const ContentSignerPins &bad : std::vector<ContentSignerPins>{{{"", {"SSH", "x", "y"}}},
                                                                       {{"a", {"PGP", "x", "y"}}},
                                                                       {{"a", {"SSH", "", "y"}}},
                                                                       {{"a", {"SSH", "x", ""}}},
                                                                       {{"a\nb", {"SSH", "x", "y"}}}})
        CHECK(saveContentSignerPins(file, bad));
    const auto broken = [&](const std::string &text) {
        writeFile(file, text);
        ContentSignerPins out{{"untouched", {}}};
        return loadContentSignerPins(file, out) && out.count("untouched");
    };
    CHECK(!broken("reluva-signers 1\npin 61 SSH 78 79\n"));
    CHECK(broken("reluva-signers 1\npin 61 SSH 78 79"));
    CHECK(broken("reluva-signers 2\n"));
    CHECK(broken("reluva-signers 1\npin 61 SSH 78 79\npin 61 SSH 78 79\n"));
    CHECK(broken("reluva-signers 1\npin 61 PGP 78 79\n"));
    CHECK(broken("reluva-signers 1\npin  SSH 78 79\n"));
    CHECK(broken("reluva-signers 1\npin 61 SSH  79\n"));
    CHECK(broken("reluva-signers 1\npin 61 SSH 78 \n"));
    CHECK(broken("reluva-signers 1\npin 0a SSH 78 79\n"));
    CHECK(broken("reluva-signers 1\npin 61 SSH 78\n"));
    CHECK(broken("reluva-signers 1\nkey 61 SSH 78 79\n"));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_signature", {
                                                                             {"minisign", testMinisign},
                                                                             {"base64", testBase64},
                                                                             {"ssh", testSsh},
                                                                             {"sign", testSign},
                                                                             {"pins", testPins},
                                                                         });
