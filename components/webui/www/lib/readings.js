// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// The readings as text, and what the states of probe and temperature mean (docs/technical.md 7).
import { add, getLang, t } from 'lgal/lib/i18n.js';

add({
  en: {
    'm.ph': 'pH', 'm.salinity': 'Salinity', 'm.conductivity': 'Conductivity', 'm.probe': 'Probe', 'm.temperature': 'Temperature',
    'm.at25': '{v} at 25 °C', 'm.dry': 'dry',
    // States
    'st.ok': 'Ready', 'st.starting': 'Starting …', 'st.off': 'Off', 'st.calibrating': 'Calibrating', 'st.uncalibrated': 'Not calibrated',
    'st.implausible': 'No usable value', 'st.wrong_ezo': 'Wrong EZO', 'st.no_ezo': 'No EZO', 'st.no_sensor': 'No sensor', 'st.no_converter': 'No converter',
    // and what to do about them
    'why.calibrating': 'Until it is finished there are no values of the tank.',
    'why.uncalibrated': 'Do not rely on the value before the probe has been calibrated.',
    'why.implausible': 'Is the probe connected and in the water?',
    'why.wrong_ezo': 'The EZO circuit in the device is the wrong one, it needs an {k}.',
    'why.no_ezo': 'The EZO circuit does not answer. Switch the device off and check whether it is plugged in correctly.',
    'why.no_sensor': 'No sensor is connected, or its cable is broken.',
    'why.implausible_t': 'The sensor is not a PT-1000, has a short circuit, or two are connected at once.',
    'why.no_converter': 'The module for the temperature (ADS1115) does not answer. Switch the device off and check whether it is plugged in correctly.',
    // Beyond a limit
    'lm.low': 'Too low', 'lm.high': 'Too high', 'lm.below': 'Below the limit of {v}.', 'lm.above': 'Above the limit of {v}.', 'lm.range': 'Limits', 'lm.both': '{low} to {high}',
    // Rating of the probe
    'pr.good': 'good', 'pr.aging': 'aging', 'pr.worn': 'worn', 'pr.doubtful': 'doubtful', 'pr.calibrated': 'calibrated', 'pr.uncalibrated': 'not calibrated',
    'pr.unknown': 'not known',
  },
});

// Number with min to max decimals, "–" without a value. Unlike num() of the core it keeps zeros at the
// end, and it has no separator for thousands that could pass for a decimal one.
export function digits(v, min, max = min) {
  if (v === null || v === undefined) return '–';
  return Number(v).toLocaleString(getLang(), { minimumFractionDigits: min, maximumFractionDigits: max, useGrouping: false }).replace('-', '−');
}

// Conductivity in the unit that is on the bottles: [text, unit]
export const conductivity = us => (us >= 10000 ? [digits(us / 1000, 1), 'mS/cm'] : [digits(us, us < 100 ? 1 : 0), 'µS/cm']);

// What the device measures besides the temperature: 'ph', 'ec' or 'temp' (nothing). Without a stored kind
// it is what the EZO is made for: also 'other', or null as long as there is none.
export const kindOf = s => s.info?.device.kind || s.meter.probe.kind;

// The values that can have limits and are kept in the history, by their name in the API. digits: of a limit; shown: of a
// reading; span: a chart covers at least so much
export const kLimits = {
  ph: { name: 'ph', unit: 'pH', digits: 2, shown: 2, max: 14, span: () => 0.2 },
  psu: { name: 'salinity', unit: 'PSU', digits: 2, shown: 1, max: 50, span: () => 0.6 },
  us_cm: { name: 'conductivity', unit: 'µS/cm', digits: 0, shown: 0, max: 500000, span: v => Math.max(1, v * 0.03) },
  celsius: { name: 'temperature', unit: '°C', digits: 2, shown: 1, max: 50, span: () => 1 },
};
// Which of them the probe of this device has, null without one
export const limitOfProbe = s => ({ ph: 'ph', ec: s.config.water === 'fresh' ? 'us_cm' : 'psu' }[kindOf(s)] || null);
// and all of the device. A fixed temperature needs no limit.
export const limited = s => [limitOfProbe(s), (kindOf(s) === 'temp' || s.config.temperature_source === 'sensor') && 'celsius'].filter(Boolean);

// What a card says about the limits of its value: chip and hint while it is beyond one, and what they are
export function limitsOf(s, part) {
  const key = part === 'probe' ? limitOfProbe(s) : 'celsius', side = s.meter[part].limit;
  if (!key) return {};
  const text = v => digits(v, kLimits[key].shown, kLimits[key].digits), unit = key === 'ph' ? '' : ' ' + kLimits[key].unit;
  const { low, high } = s.config.limits[key], from = low !== null && text(low), to = high !== null && text(high);
  return {
    chip: side && { cls: 'err', text: t('lm.' + side) },
    hint: side && t(side === 'low' ? 'lm.below' : 'lm.above', { v: (side === 'low' ? from : to) + unit }),
    range: from && to ? t('lm.both', { low: from, high: to }) + unit : from ? `≥ ${from}${unit}` : to ? `≤ ${to}${unit}` : '',
  };
}

// The value of the probe: title, text, unit, and more to say about it
export function probeValue(s) {
  const p = s.meter.probe, kind = kindOf(s);
  if (kind === 'ph') return { title: t('m.ph'), text: digits(p.ph, 2) };
  if (kind !== 'ec') return { title: t('m.probe'), text: '–' };
  const known = p.us_cm !== null && p.us_cm !== undefined, [text, unit] = known ? conductivity(p.us_cm) : ['–', ''];
  if (s.config?.water === 'fresh') return { title: t('m.conductivity'), text, unit };
  return { title: t('m.salinity'), text: digits(p.psu, 1), unit: known ? 'PSU' : '', more: known && t('m.at25', { v: `${text} ${unit}` }) };
}

// A state as chip: colour and text. Faults are yellow like the status light.
export function stateChip(state) {
  const cls = { ok: 'ok', calibrating: 'svc', starting: '', off: '' }[state] ?? 'warn';
  return { cls, text: t('st.' + state) };
}

// What to do about the state of the probe or of the temperature, '' when there is nothing to do
export function probeHint(s) {
  const { state } = s.meter.probe;
  if (state === 'wrong_ezo') return t('why.wrong_ezo', { k: { ph: 'EZO pH', ec: 'EZO EC' }[s.info?.device.kind] || 'EZO pH / EZO EC' });
  return ['calibrating', 'uncalibrated', 'implausible', 'no_ezo'].includes(state) ? t('why.' + state) : '';
}
export function temperatureHint({ state }) {
  if (state === 'implausible') return t('why.implausible_t');
  return ['calibrating', 'no_sensor', 'no_converter'].includes(state) ? t('why.' + state) : '';
}

// The probe in one word: its rating (7.3) after a calibration. A conductivity probe has none.
export function calibratedChip(condition) {
  const key = condition || 'calibrated';
  return { key, cls: ['good', 'calibrated'].includes(key) ? 'ok' : 'warn', text: t('pr.' + key) };
}
export const rating = ({ calibration, condition }) => calibratedChip(calibration.points ? condition : 'uncalibrated');

// What a probe is calibrated in, as it is on the bottle: "10.06", "53 mS/cm"; null is the dry probe in the air
export function solution(kind, value) {
  if (value === null) return t('m.dry');
  if (kind === 'ph') return digits(value, 0, 2);
  return value >= 10000 ? digits(value / 1000, 0, 2) + ' mS/cm' : digits(value, 0, 1) + ' µS/cm';
}

export const date = utc => (utc ? new Date(utc * 1000).toLocaleDateString(getLang()) : t('pr.unknown'));
