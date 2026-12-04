"""Unit-тести безпеки: хеші, токени пристрою, JWT."""

from datetime import datetime, timedelta, timezone

import jwt
import pytest

from app.core.config import get_settings
from app.core.exceptions import UnauthorizedError
from app.core.security import (
    create_access_token,
    decode_access_token,
    generate_device_token,
    hash_device_token,
    hash_password,
    safe_equal,
    verify_password,
)


class TestDeviceToken:
    def test_hash_is_sha256_hex(self):
        h = hash_device_token("abc")
        assert len(h) == 64
        assert h == hash_device_token("abc")
        assert all(c in "0123456789abcdef" for c in h)

    def test_hash_matches_known_value(self):
        # sha256("abc")
        assert hash_device_token("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"

    def test_hash_does_not_leak_token(self):
        token = "super-secret-token"
        assert token not in hash_device_token(token)

    def test_generated_token_is_urlsafe_and_long(self):
        t = generate_device_token()
        assert len(t) >= 32
        assert t != generate_device_token()

    def test_safe_equal(self):
        assert safe_equal("abc", "abc") is True
        assert safe_equal("abc", "abd") is False
        assert safe_equal("", "") is True


class TestPassword:
    async def test_hash_and_verify_roundtrip(self):
        h = await hash_password("Passw0rd!")
        assert h != "Passw0rd!"
        assert await verify_password(h, "Passw0rd!") is True

    async def test_wrong_password_rejected(self):
        h = await hash_password("Passw0rd!")
        assert await verify_password(h, "wrong-pass") is False

    async def test_salts_differ(self):
        h1 = await hash_password("same-pass")
        h2 = await hash_password("same-pass")
        assert h1 != h2  # argon2: різний salt


class TestJwt:
    def test_roundtrip(self):
        token = create_access_token(42, "client")
        payload = decode_access_token(token)
        assert payload["sub"] == "42"
        assert payload["role"] == "client"
        assert "exp" in payload

    def test_expired_token_rejected(self):
        s = get_settings()
        past = datetime.now(timezone.utc) - timedelta(minutes=5)
        token = jwt.encode(
            {"sub": "1", "role": "client", "iat": past, "exp": past},
            s.jwt_secret,
            algorithm=s.jwt_algorithm,
        )
        with pytest.raises(UnauthorizedError):
            decode_access_token(token)

    def test_wrong_secret_rejected(self):
        token = jwt.encode(
            {"sub": "1", "role": "client", "exp": datetime.now(timezone.utc) + timedelta(hours=1)},
            "wrong-secret-key-that-is-long-enough-0123456789",
            algorithm="HS256",
        )
        with pytest.raises(UnauthorizedError):
            decode_access_token(token)

    def test_missing_sub_rejected(self):
        s = get_settings()
        token = jwt.encode(
            {"role": "client", "exp": datetime.now(timezone.utc) + timedelta(hours=1)},
            s.jwt_secret,
            algorithm=s.jwt_algorithm,
        )
        with pytest.raises(UnauthorizedError):
            decode_access_token(token)

    def test_garbage_token_rejected(self):
        with pytest.raises(UnauthorizedError):
            decode_access_token("not-a-jwt")