# Stripe Integration Sketch — Purchase → License Key Flow

End-to-end flow: player buys plugin via Stripe Checkout → webhook triggers license key issuance → plugin validates key offline.

## High-level flow

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                       PLAYER (Free Web → Plugin)                             │
│                                                                               │
│  Plays free game in browser → Game Over / wants DAW access → "Get Plugin"   │
└──────────────────────────────┬──────────────────────────────────────────────┘
                               │
                               ▼
              ┌────────────────────────────────┐
              │  SITE / WEB UI ("Get Plugin" CTA) │
              │  Redirects to: /checkout         │
              └────────────────┬─────────────────┘
                               │
                               ▼
         ┌─────────────────────────────────────────┐
         │  OUR CHECKOUT PAGE (on our backend)      │
         │  • Requires login (magic-link or password) │
         │  • Shows plugin price + VAT/tax estimate │
         │  • Redirects to Stripe Checkout Session │
         └─────────────┬──────────────────────────┘
                       │
                       ▼
       ┌──────────────────────────────────────────┐
       │  STRIPE CHECKOUT (client-facing)          │
       │  • Payment form (card, Apple Pay, etc.)  │
       │  • Collects billing address for tax     │
       │  • Returns: session_id + customer info  │
       └────────────┬─────────────────────────────┘
                    │
         ┌──────────┴──────────┐
         │                     │
         ▼ (success)           ▼ (cancel)
  ┌────────────────┐    ┌──────────────────┐
  │ Payment OK     │    │ Player cancelled │
  │ session_id     │    │ → show error     │
  │ confirmed      │    │ → back to store  │
  └────────┬───────┘    └──────────────────┘
           │
           ▼
    ┌──────────────────────────────────┐
    │  STRIPE WEBHOOK (server-side)     │
    │  Event: charge.succeeded          │
    │  • Validates signature            │
    │  • Extracts: session_id, email    │
    │  • Maps session_id → account      │
    └────────┬─────────────────────────┘
             │
             ▼
    ┌──────────────────────────────────────┐
    │  SIGNING ENDPOINT (isolated route)    │
    │  • Auth-gated, key-secured           │
    │  • Fetches account by email          │
    │  • Generates machine-bound key file  │
    │  • Stores: serial, account, machine  │
    │    (for seat binding + revocation)   │
    └────────┬──────────────────────────────┘
             │
             ▼
    ┌──────────────────────────────────────────┐
    │  KEY FILE GENERATED (RSA-signed)         │
    │  • Bound to this machine's ID            │
    │  • Perpetual (no expiry)                 │
    │  • Embedded: email, account info         │
    │  • Signature verified w/ embedded pubkey │
    └────────┬──────────────────────────────────┘
             │
             ▼
    ┌─────────────────────────────────────────┐
    │  DELIVER KEY TO PLAYER                   │
    │  • Webhook marks session as processed   │
    │  • Player downloads plugin installer    │
    │  • Player enters license in activation  │
    │  • Key file applied → plugin unlocked   │
    │  • License state cached OFFLINE         │
    └─────────────────────────────────────────┘
```

## Detailed steps

### 1. Checkout Page (Our Backend)

**Route:** `POST /checkout/create-session` (requires user login)

**Input:**
```javascript
{
  account_id: "...",        // already logged in
  product_id: "plugin"      // hardcoded for v1
}
```

**Process:**
1. Validate account exists + email confirmed (no bogus purchases)
2. Create Stripe Checkout Session:
   ```javascript
   const session = await stripe.checkout.sessions.create({
     customer_email: account.email,  // auto-fill email
     line_items: [{
       price: process.env.STRIPE_PLUGIN_PRICE_ID,  // "$9.99/month" or "$99.99 one-time"
       quantity: 1
     }],
     mode: 'payment',  // one-time (not 'subscription')
     success_url: `https://yoursite.com/checkout/success?session_id={CHECKOUT_SESSION_ID}`,
     cancel_url: `https://yoursite.com/checkout/cancelled`,
     metadata: {
       account_id: account.id,  // so webhook can map back
       product: 'plugin'
     }
   });
   ```
3. Store mapping: `checkout_sessions.create({ stripe_session_id, account_id, created_at })`
4. Return `{ session_id: session.id }` → redirect browser to `session.url`

### 2. Stripe Checkout (Client-facing)

**Process:**
1. Stripe's hosted checkout form
2. Player enters card, billing address → Stripe validates + collects VAT/tax
3. On success → `POST /checkout/success` with `session_id`
4. On cancel → `GET /checkout/cancelled` (show "order cancelled" message)

### 3. Webhook Endpoint (On Payment Success)

**Route:** `POST /webhooks/stripe` (signature-validated)

**Input:**
Stripe event: `charge.succeeded` with session metadata

**Process:**
```javascript
// Validate signature (using process.env.STRIPE_WEBHOOK_SECRET)
const sig = req.headers['stripe-signature'];
let event;
try {
  event = stripe.webhooks.constructEvent(
    req.rawBody,
    sig,
    process.env.STRIPE_WEBHOOK_SECRET
  );
} catch (err) {
  res.status(400).send(`Webhook error: ${err.message}`);
  return;
}

// Extract payment info
const { id: charge_id, customer_email } = event.data.object;
const session_id = event.data.object.metadata?.session_id;

// Lookup account by email
const account = await db.query(
  'SELECT id FROM accounts WHERE email = $1',
  [customer_email]
);

if (!account) {
  // Account deleted between checkout and payment? Skip (or log alert).
  res.status(200).json({ received: true });
  return;
}

// Mark purchase
await db.query(
  'INSERT INTO plugin_purchases (account_id, charge_id, purchased_at) VALUES ($1, $2, NOW())',
  [account.id, charge_id]
);

// Trigger license key generation
await issueKeyFile({
  account_id: account.id,
  email: customer_email,
  charge_id: charge_id
});

res.status(200).json({ received: true });
```

### 4. Key File Issuance (Signing Endpoint)

**Route:** `POST /licensing/issue-key` (auth-gated, called by webhook)

**Input:**
```javascript
{
  account_id: "...",
  email: "...",
  charge_id: "...",
  machine_id: "..." // optional: set during online activation
}
```

**Process:**
```javascript
// Signing endpoint — holds the RSA private key

// 1. Validate the account owns this purchase
const purchase = await db.query(
  'SELECT charge_id FROM plugin_purchases WHERE account_id = $1 AND charge_id = $2',
  [account_id, charge_id]
);
if (!purchase) {
  throw new Error('Purchase not found');
}

// 2. Generate key file (if machine_id provided — online activation)
//    Otherwise, generate a "generic" key that awaits machine binding later
const serialNumber = generateSerial(account_id, charge_id);
const keyFile = await juce.KeyFileGeneration.generate({
  keyText: process.env.RSA_PRIVATE_KEY,  // from managed secrets, NEVER in code
  licenseeName: account.email,
  licenseKey: serialNumber,
  machineIDs: machine_id ? [machine_id] : [],  // bind to this machine (if provided)
  expiryTime: null  // perpetual — no trial expiry
});

// 3. Store serial + machine binding for seat enforcement + revocation
await db.query(
  `INSERT INTO license_serials (account_id, serial, machine_id, created_at, bound_at)
   VALUES ($1, $2, $3, NOW(), $4)`,
  [
    account_id,
    serialNumber,
    machine_id,
    machine_id ? new Date() : null  // only mark bound if provided
  ]
);

// 4. Return key file to player
return {
  keyFile: keyFile,         // the machine-bound RSA-signed file
  licenseSerialNumber: serialNumber,
  boundMachine: machine_id || null
};
```

### 5. Plugin Activation (Client-side, in the plugin)

The player opens the plugin, sees **Activation Panel** (off the ATTRACT screen):

**Online activation** (normal case):
```
┌──────────────────────────────────┐
│  Plugin Activation Panel          │
├──────────────────────────────────┤
│ Email: [player@example.com]      │
│ License Serial: [enter serial]   │
│ [Activate]  [Offline Activation] │
└──────────────────────────────────┘
```

1. User enters email + serial from purchase confirmation email
2. Plugin posts to signing endpoint: `POST /licensing/activate`
   ```javascript
   {
     email: "...",
     serial: "...",
     machine_id: getLocalMachineID()  // from JUCE::OnlineUnlockStatus
   }
   ```
3. Signing endpoint validates the serial, generates the key file (bound to this machine)
4. Plugin receives key file, applies it via `OnlineUnlockStatus::applyActivationKey(keyFile)`
5. **`OnlineUnlockStatus` verifies the RSA signature against the embedded public key**
6. If valid → unlocked state cached locally (OFFLINE, never asks the server again)
7. If invalid → falls back to locked plugin (full game, pink-noise, BOOST only)

**Offline activation** (backup, for studios with no internet on the audio machine):
```
Plugin generates a REQUEST FILE:
  {
    email: "...",
    serial: "...",
    machine_id: "..."
  }

Player transfers to any connected machine, posts to signing endpoint,
gets back a KEY FILE, transfers it back to the audio machine.

Plugin applies the KEY FILE locally (same verification as above).
```

## License Key File Structure (JUCE `KeyFileGeneration`)

The key file is **text** (or binary, depending on platform):

```
// Example (text format, RSA-signed)
// ════════════════════════════════════════════════════════════════════
// This file was generated by the FreqHunter Licensing Server
// Do NOT edit manually. Signature mismatch will invalidate the key.
// ════════════════════════════════════════════════════════════════════

// Licensed to:
LICENSEE_NAME: player@example.com

// Product Serial:
LICENSE_KEY: SERIAL-ABC123XYZ789

// Machine binding (prevents casual sharing):
MACHINE_IDS:
  machine-uuid-12345-abcde

// Validity:
EXPIRY_TIME: 0 (perpetual)

// ════════════════════════════════════════════════════════════════════
// RSA-2048 Signature (verified against embedded public key):
RSA_SIGNATURE: MIIEpAIBAAKCAQEA... [base64 encoded]
```

## Plugin State at Load

On every launch, the app shell:

```javascript
// In GamifiedEQAudioProcessorEditor constructor:

const unlockStatus = new juce.OnlineUnlockStatus();
const isUnlocked = unlockStatus.loadStateFromFile();

if (isUnlocked && unlockStatus.isOnlineActivationExpired()) {
  // Check for revocation (opportunistic — perpetual keys never expire)
  // For now, skip (perpetual keys have no grace period)
}

if (isUnlocked) {
  // LICENSED
  surface.showFullPlugin();      // DAW insert + modes + cosmetics
  audioSource.allowInsertMode(); // DAW audio source available
} else {
  // UNLICENSED (locked)
  surface.showLockedPlugin();    // Full game, pink-noise, BOOST only
  audioSource.forceNoiseMode();  // Only pink noise available
  showActivationPanel();         // "Activate to unlock" option
}
```

## Seat Management (3-per-licence)

The `license_serials` table enforces a **seat limit**:

```javascript
// At activation, check seat count:
const boundSeats = await db.query(
  `SELECT COUNT(*) as count FROM license_serials 
   WHERE account_id = $1 AND machine_id IS NOT NULL`,
  [account_id]
);

if (boundSeats.count >= 3) {
  // Offer deactivation option:
  // "You have 3 machines activated. Deactivate one to activate this machine?"
  throw new Error('Seat limit reached. Visit your account to deactivate a machine.');
}

// Otherwise, bind this machine.
```

**Self-service deactivation:**

From within the plugin's **Account / Licensing** panel, player clicks "Deactivate This Machine":

```javascript
POST /licensing/deactivate
{
  account_id: "...",
  machine_id: "..."
}

// Backend:
await db.query(
  `UPDATE license_serials SET deactivated_at = NOW()
   WHERE account_id = $1 AND machine_id = $2`,
  [account_id, machine_id]
);

// Next launch on a different machine: activate succeeds (seat freed)
```

## Error Cases

| Scenario | Behavior |
| --- | --- |
| **Signing endpoint unreachable at activation** | Show error + offer offline path; never block plugin (locked mode runs underneath). |
| **Serial not found / already consumed** | "Serial not recognized. Check your email or contact support." |
| **Machine mismatch** (key file copied to unbound machine) | Signature fails → locked plugin; prompt to reactivate (takes a free seat). |
| **3 seats already bound** | Show list of bound machines + option to deactivate one. |
| **Tampered key file** | RSA signature check fails → silently degrade to locked plugin. |
| **Internet restored after offline activation** | Next opportunistic check validates seat is still active; if deactivated remotely, downgrades to locked at next load. |

## Security Notes

1. **Private key stored securely:**
   - Railway: use **Secrets** (encrypted, injected at runtime)
   - Supabase: use **SQL Secrets** or fetch from a separate KMS
   - Never in `.env` file, never in git, never logged

2. **Webhook signature validation:**
   - Always verify `stripe-signature` header (prevents replay attacks)
   - Use `stripe.webhooks.constructEvent()` (handles validation)

3. **Key file is RSA-signed:**
   - Public key embedded in plugin binary (can't be rotated without a rebuild)
   - Private key never leaves the signing endpoint
   - Signature verified OFFLINE in the plugin (no per-launch server call)

4. **Serial reuse:**
   - Each serial tied to one account + one purchase
   - Serial consumed once (marked `used_at`)
   - Re-using the same serial on a different machine requires deactivating the old one

5. **Seat binding:**
   - Machine IDs are platform-specific UUIDs (not IP, not MAC address)
   - Binding prevents casual file sharing (copying key to a friend's computer fails machine check)
   - Self-service deactivation keeps friction low

## Deployment Checklist

- [ ] **Stripe account created** + API keys in Railway secrets
- [ ] **Price configured** in Stripe Dashboard (one-time payment, amount in USD/EUR/etc.)
- [ ] **RSA keypair generated** (one per environment: dev + prod)
- [ ] **Private key stored** in Railway secrets / Supabase KMS, never in code
- [ ] **Public key embedded** in plugin's `juce_product_unlocking` config
- [ ] **Webhook endpoint** `/webhooks/stripe` deployed + URL registered in Stripe Dashboard
- [ ] **License tables** in Supabase (`plugin_purchases`, `license_serials`, `accounts`)
- [ ] **Activation UI** in plugin's Settings/Licensing panel (tied to activation dialog)
- [ ] **Checkout page** at `/checkout` (login required, redirects to Stripe)
- [ ] **Success/cancelled pages** at `/checkout/success` + `/checkout/cancelled`
- [ ] **Test flow end-to-end** (Stripe test keys, test card, verify key file generated + plugin unlocks)
- [ ] **Seat management** UI in Settings (list bound machines, deactivate self-service)
- [ ] **Rate limits** on `/licensing/activate` (e.g., 5 per minute per IP)

## Post-Deployment Ops

- **Monitor Stripe webhook logs** — retried 3 times if they fail
- **Audit license_serials table** — watch for spam activation attempts
- **Backup RSA private key** (in case KMS becomes unavailable; decrypt from backup once, restore to KMS)
- **Rotate RSA key after N months** (new key → new binary build, old public key still in old builds, both validate)
