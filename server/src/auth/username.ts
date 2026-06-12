/*
    Username rules (docs/specs/server-database.md -> Identity):
    claimed, unique (case-insensitive), profanity-filtered.

    3–16 chars, A–Z a–z 0–9 _ only.
*/

const USERNAME_RE = /^[A-Za-z0-9_]{3,16}$/;

/*
    ⚠️ PLACEHOLDER profanity list — deliberately tiny. Before launch, replace
    with a maintained deny-list (plus leetspeak/substring normalization) and a
    review path; the spec's Identity section requires a real profanity filter.
    Matching is case-insensitive substring over the candidate name.
*/
const PROFANITY_PLACEHOLDER: string[] = [
  'fuck',
  'shit',
  'cunt',
  'bitch',
  'nazi',
];

export type UsernameError = 'invalid_format' | 'profanity';

/** Returns null if acceptable, otherwise the reason. */
export function validateUsername(username: string): UsernameError | null {
  if (typeof username !== 'string' || !USERNAME_RE.test(username)) {
    return 'invalid_format';
  }
  const lower = username.toLowerCase();
  for (const word of PROFANITY_PLACEHOLDER) {
    if (lower.includes(word)) return 'profanity';
  }
  return null;
}
