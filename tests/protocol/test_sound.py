"""ClientboundUpdateSoundData's event, which 2193 writes once per slot and 2225 once, and the sounds of a
thrown item, which are the projectile's own from 2259."""

from __future__ import annotations

import struct

import pytest

from endweave._pipeline import Translator

OLD = 2168
NEW = 2193
NEWEST = 2225
DROP_4 = 2259

LEVEL_SOUND_EVENT = 123
CLIENTBOUND_UPDATE_SOUND_DATA = 348

HANDLE = struct.pack("<Q", 42)
STOP = 0
SET_VOLUME = 1
FADE = 3
RESUME = 6


def event(case: int, *values: float) -> bytes:
    return bytes([case]) + b"".join(struct.pack("<f", value) for value in values)


def slots(*events: bytes) -> bytes:
    return HANDLE + b"".join(events)


def tagged(case: int, *values: float) -> bytes:
    return HANDLE + bytes([case]) + event(case, *values)


def string(value: str) -> bytes:
    return bytes([len(value)]) + value.encode()


def level_sound_event(sound: str, actor_identifier: str) -> bytes:
    position = struct.pack("<3f", 1, 64, 2)
    return string(sound) + position + b"\x01" + string(actor_identifier) + bytes(2) + b"\xff" * 8 + b"\x00"


class TestThrownItem:
    @pytest.mark.parametrize("target", [OLD, NEW, NEWEST])
    @pytest.mark.parametrize("thrown", ["minecraft:egg", "minecraft:ice_ball", "minecraft:snowball"])
    def test_is_thrown_by_the_player_for_an_older_client(self, thrown: str, target: int) -> None:
        translated = Translator(DROP_4, target).translate(LEVEL_SOUND_EVENT, level_sound_event("throw", thrown))

        assert translated == level_sound_event("throw", "minecraft:player")

    @pytest.mark.parametrize(
        ("thrown", "sound"),
        [
            ("minecraft:ice_ball", "ice_ball.break"),
            ("minecraft:splash_potion", "glass"),
            ("minecraft:xp_bottle", "glass"),
        ],
    )
    def test_breaks_with_the_sound_an_older_client_has(self, thrown: str, sound: str) -> None:
        translated = Translator(DROP_4, NEWEST).translate(LEVEL_SOUND_EVENT, level_sound_event("land", thrown))

        assert translated == level_sound_event(sound, thrown)

    @pytest.mark.parametrize(
        ("sound", "actor"),
        [("throw", "minecraft:witch"), ("land", "minecraft:horse")],
    )
    def test_leaves_the_sounds_of_other_actors(self, sound: str, actor: str) -> None:
        payload = level_sound_event(sound, actor)

        assert Translator(DROP_4, NEWEST).translate(LEVEL_SOUND_EVENT, payload) == payload

    def test_is_left_alone_for_a_newer_client(self) -> None:
        payload = level_sound_event("throw", "minecraft:player")

        assert Translator(NEWEST, DROP_4).translate(LEVEL_SOUND_EVENT, payload) == payload


class TestUpdateSoundData:
    def test_gives_a_newer_client_the_event_of_every_slot(self) -> None:
        payload = slots(*[event(SET_VOLUME, 0.5)] * 7)

        assert Translator(NEW, NEWEST).translate(CLIENTBOUND_UPDATE_SOUND_DATA, payload) == tagged(SET_VOLUME, 0.5)

    def test_gives_a_newer_client_the_last_slot_as_bds_keeps_it(self) -> None:
        payload = slots(*[event(STOP)] * 6, event(RESUME))

        assert Translator(NEW, NEWEST).translate(CLIENTBOUND_UPDATE_SOUND_DATA, payload) == tagged(RESUME)

    def test_writes_an_older_client_the_event_into_every_slot(self) -> None:
        payload = tagged(FADE, 1.5, 0.25)

        assert Translator(NEWEST, NEW).translate(CLIENTBOUND_UPDATE_SOUND_DATA, payload) == slots(
            *[event(FADE, 1.5, 0.25)] * 7
        )

    def test_carries_the_event_across_every_hop(self) -> None:
        payload = slots(*[event(RESUME)] * 7)

        assert Translator(OLD, NEWEST).translate(CLIENTBOUND_UPDATE_SOUND_DATA, payload) == tagged(RESUME)
        assert Translator(NEWEST, OLD).translate(CLIENTBOUND_UPDATE_SOUND_DATA, tagged(RESUME)) == payload
