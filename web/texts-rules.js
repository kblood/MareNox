// The words of the rules the panel shows: tunnels, the mole and the hopper, mines, boulders and the Deep Hammer.
// ui.js reads them beside texts.js (the same keys must not be in both). One key a line; append only.
// {name} in a text is replaced by the value given.
export const TEXT_RULES = {
  'ui.lay_mine': { en: 'Lay mine (M)', da: 'Læg mine (M)' },
  'ui.mines_laid': { en: 'Mines laid {n} of {m}', da: 'Miner lagt {n} af {m}' },
  'ui.tunnel': { en: 'Click to go through the tunnel', da: 'Klik for at gå gennem tunnelen' },
  'ui.break': { en: 'Click to break the boulder', da: 'Klik for at knække klippen' },
  'ui.aim_hammer': { en: 'Click a green square: 8 tiles straight from one of your shafts', da: 'Klik på et grønt felt: 8 felter lige ud fra en af dine skakter' },
  'r.hammer_no_shaft': { en: '{b} needs one of your shafts or mineheads', da: '{b} kræver en af dine skakter eller minehoveder' },
  'r.hammer_reach': { en: 'Out of reach: only 8 tiles straight north, east, south or west of a shaft', da: 'Uden for rækkevidde: kun 8 felter lige nord, øst, syd eller vest for en skakt' },
  'r.mines_used': { en: 'both mines are laid', da: 'begge miner er lagt' },
  'r.mine_here': { en: 'a mine is here already', da: 'der ligger allerede en mine her' },
  'r.mine_boulder': { en: 'no mines on a boulder', da: 'ingen miner på en klippe' },
  'r.too_many': { en: 'Too many orders at once', da: 'For mange ordrer på én gang' },
  'm.mine': { en: 'Mine laid', da: 'Mine lagt' },
};
