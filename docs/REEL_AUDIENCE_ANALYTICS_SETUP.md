# Reel Audience Analytics Setup

Before the updated API is used, run `migrations/002_reel_audience_analytics.sql` once in the Supabase SQL Editor.

This migration:
- Adds optional District, State, and Country fields to `public.users`.
- Creates `public.reel_view_locations` to store one self-declared location snapshot per viewer per Reel.
- Creates `public.reel_profile_visits` to count profile opens initiated from a Reel.

The app writes District, State, and Country from the signed-in user's Edit Profile form. No GPS permission or precise location is collected.

The API exposes owner-only `GET /api/reels/{id}/audience`, and records creator-profile taps through `POST /api/reels/{id}/profile-visit`. Repeat views by the same account do not inflate the unique viewer-location count.

Follower and connection attribution is counted only when the relationship was created after the viewer's first recorded view of that Reel. Profile visits are counted once per viewer per Reel.
