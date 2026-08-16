## @file
## Shared logging configuration used by the streamline regression test harness.
## @cond DOXYGEN_SKIP_INTERNAL

from __future__ import annotations

import logging


LOGGER_NAME = "streamline.regression"
MAKE_LEVEL = 25
STREAMLINE_LEVEL = 22
LEVEL_NAMES = ("debug", "stream", "info", "make", "warning", "error", "critical")


## Formatter that colorizes regression log level names and logger suffixes.
class LevelColorFormatter(logging.Formatter):
    ## ANSI color escapes keyed by log level.
    COLORS = {
        logging.DEBUG: "\033[36m",
        MAKE_LEVEL: "\033[34m",
        STREAMLINE_LEVEL: "\033[35m",
        logging.INFO: "\033[32m",
        logging.WARNING: "\033[33m",
        logging.ERROR: "\033[31m",
        logging.CRITICAL: "\033[41m",
    }
    ## ANSI reset escape sequence.
    RESET = "\033[0m"
    ## ANSI dim escape sequence used for logger names.
    DIM = "\033[2m"

    ## Return one colorized log record string without mutating the caller's record permanently.
    #  @param record Log record being formatted.
    #  @return Formatted log line with ANSI escape sequences applied.
    def format(self, record: logging.LogRecord) -> str:
        original_levelname = record.levelname
        original_name = record.name
        color = self.COLORS.get(record.levelno, "")
        try:
            record.levelname = f"{color}{original_levelname:<7}{self.RESET}"
            name = original_name.removeprefix("streamline.regression.")
            record.name = f"{self.DIM}{name}{self.RESET}"
            return super().format(record)
        finally:
            record.levelname = original_levelname
            record.name = original_name


def _log_for_level(self: logging.Logger, level: int, message: str, *args: object, **kwargs: object) -> None:
    if self.isEnabledFor(level):
        self._log(level, message, args, **kwargs)


def _install_custom_levels() -> None:
    logging.addLevelName(MAKE_LEVEL, "MAKE")
    logging.addLevelName(STREAMLINE_LEVEL, "STREAM")

    if not hasattr(logging.Logger, "make"):
        setattr(
            logging.Logger,
            "make",
            lambda self, message, *args, **kwargs: _log_for_level(self, MAKE_LEVEL, message, *args, **kwargs),
        )
    if not hasattr(logging.Logger, "streamline"):
        setattr(
            logging.Logger,
            "streamline",
            lambda self, message, *args, **kwargs: _log_for_level(
                self, STREAMLINE_LEVEL, message, *args, **kwargs
            ),
        )


def parse_level_name(value: str) -> int:
    _install_custom_levels()
    normalized = value.strip().lower()
    levels = {
        "debug": logging.DEBUG,
        "stream": STREAMLINE_LEVEL,
        "info": logging.INFO,
        "make": MAKE_LEVEL,
        "warning": logging.WARNING,
        "error": logging.ERROR,
        "critical": logging.CRITICAL,
    }
    try:
        return levels[normalized]
    except KeyError as exc:
        choices = ", ".join(LEVEL_NAMES)
        raise ValueError(f"unknown log level {value!r}; expected one of: {choices}") from exc


def init_logger(level: int = MAKE_LEVEL) -> logging.Logger:
    _install_custom_levels()
    logger = logging.getLogger(LOGGER_NAME)
    logger.setLevel(level)
    logger.propagate = False

    if not logger.handlers:
        handler = logging.StreamHandler()
        handler.setFormatter(LevelColorFormatter("%(levelname)s %(name)s: %(message)s"))
        logger.addHandler(handler)

    return logger


def setup_logging(level: int = MAKE_LEVEL) -> logging.Logger:
    return init_logger(level)


def get_logger(name: str | None = None) -> logging.Logger:
    base_logger = logging.getLogger(LOGGER_NAME)
    if name is None or not name:
        return base_logger

    normalized = name
    if normalized.startswith("scripts.tests."):
        normalized = normalized[len("scripts.tests."):]
    if normalized.startswith("scripts."):
        normalized = normalized[len("scripts."):]
    if normalized.startswith(LOGGER_NAME):
        return logging.getLogger(normalized)
    return logging.getLogger(f"{LOGGER_NAME}.{normalized}")
## @endcond
