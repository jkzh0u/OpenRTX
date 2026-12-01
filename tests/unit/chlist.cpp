/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/*
 * Channel list image checks, on the image scripts/chlist.py builds from
 * tests/unit/tetra_ids_list.h (CHLIST_IMAGE).
 */

#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "core/chlist.h"

static std::vector<uint8_t> load()
{
    std::vector<uint8_t> image;
    FILE *f = std::fopen(CHLIST_IMAGE, "rb");
    REQUIRE(f != nullptr);
    int c;
    while ((c = std::fgetc(f)) != EOF)
        image.push_back((uint8_t)c);
    std::fclose(f);
    return image;
}

/** Recompute the CRC after changing the image */
static void reseal(std::vector<uint8_t> &image)
{
    uint32_t crc = chlist_crc32(image.data() + CHLIST_HEADER_SIZE,
                                image.size() - CHLIST_HEADER_SIZE);
    for (int i = 0; i < 4; i++)
        image[12 + i] = (uint8_t)(crc >> (8 * i));
}

TEST_CASE("Channel list CRC is CRC-32", "[chlist]")
{
    REQUIRE(chlist_crc32("123456789", 9) == 0xcbf43926u);
}

TEST_CASE("Channel list image is read", "[chlist]")
{
    std::vector<uint8_t> image = load();

    REQUIRE(chlist_open(image.data(), image.size()) == 0);
    REQUIRE(chlist_valid());
    REQUIRE(chlist_filterCount() == 3);
    REQUIRE(std::strcmp(chlist_filterName(0), "Subway") == 0);
    REQUIRE(chlist_filterName(3) == nullptr);

    struct chlistId id;
    REQUIRE(chlist_id(0, &id));
    REQUIRE(id.ssi != 0);
    REQUIRE(!chlist_id(chlist_idCount(), &id));

    struct chlistRange r;
    REQUIRE(chlist_rangeCount() > 0);
    REQUIRE(chlist_range(0, &r));
    REQUIRE(std::string(r.format).find("%u") != std::string::npos);

    // More room than the image is fine
    image.resize(image.size() + 100, 0xff);
    REQUIRE(chlist_open(image.data(), image.size()) == 0);
}

TEST_CASE("Damaged channel list images are refused", "[chlist]")
{
    const std::vector<uint8_t> good = load();
    std::vector<uint8_t> image;

    // Erased flash, or too small
    std::vector<uint8_t> erased(4096, 0xff);
    REQUIRE(chlist_open(erased.data(), erased.size()) == -1);
    REQUIRE(chlist_open(good.data(), 16) == -1);
    REQUIRE(chlist_open(nullptr, 0) == -1);

    // Another version; version 1, without priorities, is still read
    image = good;
    image[4] = CHLIST_VERSION + 1;
    REQUIRE(chlist_open(image.data(), image.size()) == -2);
    image[4] = 0;
    REQUIRE(chlist_open(image.data(), image.size()) == -2);
    image[4] = 1;
    REQUIRE(chlist_open(image.data(), image.size()) == 0);

    // Cut short
    REQUIRE(chlist_open(good.data(), good.size() - 1) == -3);

    // A byte changed
    image = good;
    image[CHLIST_HEADER_SIZE] ^= 1;
    REQUIRE(chlist_open(image.data(), image.size()) == -4);

    // A name format that is not one %u, CRC fixed
    image = good;
    static const char pct[] = "%u";
    auto at = std::search(image.begin(), image.end(), pct, pct + 2);
    REQUIRE(at != image.end());
    at[1] = 's';
    reseal(image);
    REQUIRE(chlist_open(image.data(), image.size()) == -5);

    // A name past the strings, CRC fixed
    image = good;
    image[CHLIST_HEADER_SIZE + 8] = 0xff; // first channel's name
    image[CHLIST_HEADER_SIZE + 9] = 0xff;
    reseal(image);
    REQUIRE(chlist_open(image.data(), image.size()) == -5);

    // After a refusal the list is empty
    REQUIRE(!chlist_valid());
    REQUIRE(chlist_filterCount() == 0);
    REQUIRE(chlist_idCount() == 0);
    REQUIRE(chlist_channelCount() == 0);
    REQUIRE(chlist_dmrCount() == 0);
}

/** A DMR contacts extension (core/chlist.h) for an image */
static std::vector<uint8_t> dmrExtension()
{
    static const char names[] = "Radio One\0Radio Two";
    std::vector<uint8_t> rest;
    auto put32 = [](std::vector<uint8_t> &v, uint32_t x) {
        for (int i = 0; i < 4; i++)
            v.push_back((uint8_t)(x >> (8 * i)));
    };
    put32(rest, 1234567);
    put32(rest, 0);
    put32(rest, 7654321);
    put32(rest, 10);
    /* Channel 3 (index 2), key ID 1, key 0012345678 */
    static const uint8_t key[] = { 2, 0, 1, 0x00, 0x12, 0x34, 0x56, 0x78 };
    rest.insert(rest.end(), key, key + sizeof(key));
    rest.insert(rest.end(), names, names + sizeof(names));

    std::vector<uint8_t> ext = { 'D', 'M', 'R', 'C', 2, 0, 2, 0 };
    put32(ext, (uint32_t)(20 + rest.size()));
    put32(ext, chlist_crc32(rest.data(), rest.size()));
    ext.push_back(1); /* One key */
    ext.push_back(0);
    ext.push_back(0);
    ext.push_back(0);
    ext.insert(ext.end(), rest.begin(), rest.end());
    return ext;
}

TEST_CASE("DMR contacts follow the channel list image", "[chlist]")
{
    std::vector<uint8_t> good = load();
    std::vector<uint8_t> image = good;
    image.resize((image.size() + 3) & ~(size_t)3, 0);
    size_t extAt = image.size();
    std::vector<uint8_t> ext = dmrExtension();
    image.insert(image.end(), ext.begin(), ext.end());

    REQUIRE(chlist_open(image.data(), image.size()) == 0);
    REQUIRE(chlist_dmrCount() == 2);
    REQUIRE(std::strcmp(chlist_dmrName(1234567), "Radio One") == 0);
    REQUIRE(std::strcmp(chlist_dmrName(7654321), "Radio Two") == 0);
    REQUIRE(chlist_dmrName(1111111) == nullptr);

    uint32_t cid = 0;
    const char *cname = nullptr;
    REQUIRE(chlist_dmrContact(0, &cid, &cname));
    REQUIRE(cid == 1234567);
    REQUIRE(std::strcmp(cname, "Radio One") == 0);
    REQUIRE(chlist_dmrContact(1, &cid, &cname));
    REQUIRE(cid == 7654321);
    REQUIRE_FALSE(chlist_dmrContact(2, &cid, &cname));

    uint8_t k[5], kid = 0;
    REQUIRE(chlist_dmrKey(2, k, &kid));
    REQUIRE(kid == 1);
    static const uint8_t want[] = { 0x00, 0x12, 0x34, 0x56, 0x78 };
    REQUIRE(std::memcmp(k, want, 5) == 0);
    REQUIRE_FALSE(chlist_dmrKey(0, k, &kid));

    // The image alone: no contacts, the image still read
    REQUIRE(chlist_open(good.data(), good.size()) == 0);
    REQUIRE(chlist_dmrCount() == 0);
    REQUIRE(chlist_dmrName(1234567) == nullptr);

    // A damaged extension is left out, the image used
    image[extAt + 20] ^= 1;
    REQUIRE(chlist_open(image.data(), image.size()) == 0);
    REQUIRE(chlist_valid());
    REQUIRE(chlist_dmrCount() == 0);
    REQUIRE_FALSE(chlist_dmrKey(2, k, &kid));
    image[extAt + 20] ^= 1;

    // Cut short: left out too
    REQUIRE(chlist_open(image.data(), image.size() - 1) == 0);
    REQUIRE(chlist_dmrCount() == 0);

    // Closing forgets them
    REQUIRE(chlist_open(image.data(), image.size()) == 0);
    chlist_close();
    REQUIRE(chlist_dmrCount() == 0);
}
