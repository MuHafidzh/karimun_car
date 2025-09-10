def throttle_mv(pwm):
    """
    Convert PWM (0..99) to throttle voltage (mV).
    Calibrated:
      0  → 50 mV
      29 → 1280 mV
      49 → 2126 mV
      69 → 2973 mV
      99 → 4238 mV
    """
    return 50 + (4238 - 50) / 99 * pwm


# ---- Example usage ----
for pwm in [0, 29, 49, 69, 99]:
    print(pwm, "→", round(throttle_mv(pwm)), "mV")
