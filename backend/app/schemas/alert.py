from pydantic import BaseModel, ConfigDict, Field, model_validator
from pydantic.alias_generators import to_camel


class AlertSettingsSchema(BaseModel):
    """camelCase у JSON — так, як очікує фронтенд (tempMax, maxShocks, ...)."""

    model_config = ConfigDict(alias_generator=to_camel, populate_by_name=True, from_attributes=True)

    enabled: bool = False
    temp_max: float = Field(30, ge=-80, le=150)
    temp_min: float | None = Field(None, ge=-80, le=150)
    max_shocks: int = Field(3, ge=0, le=10000)
    shock_threshold: float = Field(25, gt=0, le=500)  # м/с²

    @model_validator(mode="after")
    def check_range(self):
        if self.temp_min is not None and self.temp_min > self.temp_max:
            raise ValueError("tempMin must not exceed tempMax")
        return self
