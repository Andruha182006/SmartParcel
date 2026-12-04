"""make device_token_hash nullable for provisioning/claim flow

Revision ID: 0002
Revises: 0001
Create Date: 2026-11-15
"""
from typing import Sequence, Union

import sqlalchemy as sa
from alembic import op

revision: str = "0002"
down_revision: Union[str, None] = "0001"
branch_labels: Union[Sequence[str], None] = None
depends_on: Union[Sequence[str], None] = None


def upgrade() -> None:
    op.alter_column(
        "trackers",
        "device_token_hash",
        existing_type=sa.String(64),
        nullable=True,
    )


def downgrade() -> None:
    # Заповнюємо NULL заглушкою перед поверненням NOT NULL
    op.execute("UPDATE trackers SET device_token_hash = '' WHERE device_token_hash IS NULL")
    op.alter_column(
        "trackers",
        "device_token_hash",
        existing_type=sa.String(64),
        nullable=False,
    )
