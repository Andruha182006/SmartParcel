"""initial schema

Revision ID: 0001
Revises:
Create Date: 2026-11-13
"""
from typing import Sequence, Union

import sqlalchemy as sa
from alembic import op

revision: str = "0001"
down_revision: Union[str, None] = None
branch_labels: Union[str, Sequence[str], None] = None
depends_on: Union[str, Sequence[str], None] = None


def upgrade() -> None:
    op.create_table(
        "users",
        sa.Column("id", sa.Integer(), nullable=False),
        sa.Column("login", sa.String(64), nullable=False),
        sa.Column("password_hash", sa.String(255), nullable=False),
        sa.Column("role", sa.Enum("client", "admin", name="userrole", native_enum=False, length=16), nullable=False),
        sa.Column("created_at", sa.DateTime(timezone=True), server_default=sa.func.now(), nullable=False),
        sa.PrimaryKeyConstraint("id", name="pk_users"),
        sa.UniqueConstraint("login", name="uq_users_login"),
    )

    op.create_table(
        "trackers",
        sa.Column("id", sa.String(20), nullable=False),
        sa.Column("pin", sa.String(4), nullable=False),
        sa.Column("device_token_hash", sa.String(64), nullable=False),
        sa.Column("owner_id", sa.Integer(), nullable=True),
        sa.Column("label", sa.String(100), nullable=True),
        sa.Column("bound_at", sa.DateTime(timezone=True), nullable=True),
        sa.Column("created_at", sa.DateTime(timezone=True), server_default=sa.func.now(), nullable=False),
        sa.PrimaryKeyConstraint("id", name="pk_trackers"),
        sa.ForeignKeyConstraint(["owner_id"], ["users.id"], name="fk_trackers_owner_id_users", ondelete="SET NULL"),
    )
    op.create_index("ix_trackers_owner_id", "trackers", ["owner_id"])

    op.create_table(
        "records",
        sa.Column("id", sa.BigInteger(), autoincrement=True, nullable=False),
        sa.Column("tracker_id", sa.String(20), nullable=False),
        sa.Column("time", sa.DateTime(timezone=True), nullable=False),
        sa.Column("lat", sa.Float(), nullable=True),
        sa.Column("lng", sa.Float(), nullable=True),
        sa.Column("speed", sa.Float(), nullable=False),
        sa.Column("shock", sa.Boolean(), nullable=False),
        sa.Column("accel", sa.Float(), nullable=False),
        sa.Column("pitch", sa.Float(), nullable=False),
        sa.Column("roll", sa.Float(), nullable=False),
        sa.Column("temp", sa.Float(), nullable=True),
        sa.Column("pressure", sa.Float(), nullable=True),
        sa.Column("boot_count", sa.Integer(), nullable=False),
        sa.PrimaryKeyConstraint("id", name="pk_records"),
        sa.ForeignKeyConstraint(["tracker_id"], ["trackers.id"], name="fk_records_tracker_id_trackers", ondelete="CASCADE"),
        sa.UniqueConstraint("tracker_id", "time", name="uq_records_tracker_time"),
    )

    op.create_table(
        "tracker_diagnostics",
        sa.Column("tracker_id", sa.String(20), nullable=False),
        sa.Column("bmp", sa.Integer(), nullable=False),
        sa.Column("mpu", sa.Integer(), nullable=False),
        sa.Column("gps", sa.Integer(), nullable=False),
        sa.Column("spiffs", sa.Integer(), nullable=False),
        sa.Column("updated_at", sa.DateTime(timezone=True), server_default=sa.func.now(), nullable=False),
        sa.PrimaryKeyConstraint("tracker_id", name="pk_tracker_diagnostics"),
        sa.ForeignKeyConstraint(["tracker_id"], ["trackers.id"], name="fk_tracker_diagnostics_tracker_id_trackers", ondelete="CASCADE"),
    )

    op.create_table(
        "alert_settings",
        sa.Column("tracker_id", sa.String(20), nullable=False),
        sa.Column("enabled", sa.Boolean(), server_default=sa.text("false"), nullable=False),
        sa.Column("temp_max", sa.Float(), nullable=False),
        sa.Column("temp_min", sa.Float(), nullable=True),
        sa.Column("max_shocks", sa.Integer(), nullable=False),
        sa.Column("shock_threshold", sa.Float(), nullable=False),
        sa.PrimaryKeyConstraint("tracker_id", name="pk_alert_settings"),
        sa.ForeignKeyConstraint(["tracker_id"], ["trackers.id"], name="fk_alert_settings_tracker_id_trackers", ondelete="CASCADE"),
    )


def downgrade() -> None:
    op.drop_table("alert_settings")
    op.drop_table("tracker_diagnostics")
    op.drop_table("records")
    op.drop_index("ix_trackers_owner_id", table_name="trackers")
    op.drop_table("trackers")
    op.drop_table("users")
