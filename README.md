# utanexa-cpp-api

C++17 analytics API for UtaNexa posts and reels.

## Environment
`DATABASE_URL` (required), `PORT` (default 10000).

## Endpoints
- `GET /health`
- `GET /api/posts/{id}/analytics?metric=&range=`
- `GET /api/reels/{id}/analytics?metric=&range=`
- `POST /api/posts/{id}/view`
- `POST /api/reels/{id}/view`

## Build
    cmake -S . -B build && cmake --build build

See `docs/POST_ANALYTICS_SETUP.md` for database setup.
