import time
from collections import defaultdict

from fastapi import HTTPException, status


class InMemoryRateLimiter:
    def __init__(self, max_attempts: int, window_seconds: int) -> None:
        self.max_attempts = max_attempts
        self.window_seconds = window_seconds
        self._attempts: dict[str, list[float]] = defaultdict(list)

    def check(self, key: str) -> None:
        now = time.monotonic()
        window_start = now - self.window_seconds
        attempts = [t for t in self._attempts[key] if t > window_start]
        self._attempts[key] = attempts
        if len(attempts) >= self.max_attempts:
            raise HTTPException(
                status_code=status.HTTP_429_TOO_MANY_REQUESTS,
                detail="Too many attempts, try again later",
            )
        attempts.append(now)

    def reset(self, key: str | None = None) -> None:
        """Скидає лічильники (для тестів та адміністрування)."""
        if key is None:
            self._attempts.clear()
        else:
            self._attempts.pop(key, None)


# 5 спроб на трекер за 15 хвилин
claim_limiter = InMemoryRateLimiter(max_attempts=5, window_seconds=15 * 60)
