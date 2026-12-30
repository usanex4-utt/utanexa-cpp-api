# Live Reel Location Setup

1. Run `migrations/003_reel_play_locations.sql` once in the Supabase SQL Editor.
2. Deploy this API. The Docker build downloads the DB-IP City Lite database (about 120 MB compressed).
3. Deploy the app (web and mobile).

Each play of someone else's Reel is stored with city, state and country derived from the viewer's IP.
The IP itself is not stored. Plays are counted from the day this is deployed.

- `GET /api/reels/locations` - all of the signed-in creator's Reels
- `GET /api/reels/{id}/locations` - one Reel (owner only)

`live` covers the last 5 minutes. City-level accuracy is approximate, especially on mobile data.
Screens showing this data must keep the "IP Geolocation by DB-IP" link (licence requirement).
