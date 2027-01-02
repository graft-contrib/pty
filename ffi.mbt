///|
#borrow(nul_sep_argv, cwd_bytes, out_master_fd, out_pid)
extern "c" fn mbt_pty_spawn_raw(
  nul_sep_argv : Bytes,
  argv_bytes_len : Int32,
  argc : Int32,
  cwd_bytes : Bytes,
  cwd_len : Int32,
  cols : Int32,
  rows : Int32,
  out_master_fd : Ref[Int32],
  out_pid : Ref[Int32],
) -> Int32 = "mbt_pty_spawn_raw"
