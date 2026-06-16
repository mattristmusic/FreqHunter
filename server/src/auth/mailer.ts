/*
    Email sender abstraction — the magic-link delivery seam.

    Production provider selection (SES / Postmark / Resend / SMTP) stays
    separate from this flow (docs/specs/server-database.md -> Identity): the app
    is constructed against this interface and injected a concrete Mailer, so the
    route logic never knows which provider (or none) is behind it.

    The default ConsoleMailer just logs the link — it is what the dev server and
    the route tests use, so the whole magic-link flow is exercisable without an
    email provider configured.
*/

export interface Mailer {
  /** Deliver a sign-in link to `email`. `link` is the fully-formed verify URL. */
  sendMagicLink(email: string, link: string): Promise<void>;
}

/** Dev/test default: log the link to stdout instead of sending mail. */
export class ConsoleMailer implements Mailer {
  constructor(private readonly log: (msg: string) => void = console.log) {}

  async sendMagicLink(email: string, link: string): Promise<void> {
    this.log(`[magic-link] ${email} -> ${link}`);
  }
}
